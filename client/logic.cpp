#include <cmath>
#include <typeinfo>

#include "game.h"
#include "model.h"
#include "hexagon.h"
#include "renderer.h"
using namespace std;

namespace client
{


string toString(int i);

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
	return sqrt(pow(y2 - y1, 2) + pow(x2 - x1, 2));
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
		if(dx > 1.25f || dz > 1.2f - 0.4f * dx)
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

void SetupMenu(Game* thegame)
{
	thegame->camera.SetCamera(40.0f, thegame->camera.PI / 2, 3 * thegame->camera.PI / 8);
	base* temp = NULL;
	float x = 7.5f + 1.25f;
	for(int i = 0; i < 6; ++i)
	{
		temp = new hexagon(x, 0.0f, 0.0f, 1.0f, (color)(i + 1), GetModel(thegame, 1), 0, i);
		thegame->objects.insert(thegame->objects.end(), temp);
		x -= 2.5f;
	}
	return;
}

void InitGame(Game* thegame, int playerNum, int rings)
{
	int count = rings;
	float x, rx, rz;
	rx = 0.0f + 1.5f * (rings - 1);
	rz = 0.0f - 2.0f * (rings - 1);
	base* temp;
	for(int i = 0; i < rings * 2 - 1; ++i)
	{
		x = rx;
		for(int p = 0; p < count; ++p)
		{
			temp = new hexagon(x, 0.0f, rz, 1.0f, white, GetModel(thegame, 1), i, p);
			thegame->objects.insert(thegame->objects.end(), temp);
			x -= 2.5;
		}
		count += (i + 1 < rings ? 1 : -1);
		rx = rx + (i + 1 < rings? 1.5f : -1.5f);
		rz += 2.0;
	}
	thegame->playerNum = playerNum;
	return;
}

string toString(int i)
{
	char temp[10];
	_itoa_s(i, temp, 10);
	return (string)temp;
}
}
