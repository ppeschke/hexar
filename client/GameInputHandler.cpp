#include "GameInputHandler.h"
#include "game.h"
#include "model.h"
#include "NetworkClient.h"
#include <cctype>
using namespace std;

namespace client
{

bool getHovered(Game* thegame, int& i, int& p);
base* getHexagon(Game* thegame, int i, int p);
base* getItem(Game* thegame, int i, int p);
string WhyNot(Game* thegame, char tool);
bool MayMove(Game* thegame, base* walker, base* tile);
bool MayFire(Game* thegame, base* turret, base* target);
int SalePrice(Game* thegame, const base* item);
string toString(int i);

static void SendBuy(NetworkClient* Client, ItemType item, const base* tile)
{
	BuyItem bi = { item, static_cast<uint8_t>(tile->i), static_cast<uint8_t>(tile->p) };
	Client->SendComreg(ctBUY, &bi, sizeof(bi));
}

// What the next click does. Asking for the same thing again takes it back.
static void SetCommand(Game* thegame, char command)
{
	const bool again = (thegame->command == command);
	thegame->command = ' ';
	thegame->sel1 = nullptr;
	thegame->messages.SetNotice("");	//it was about something else
	if(again)
		return;
	const string why = WhyNot(thegame, command);
	if(!why.empty())
	{
		thegame->messages.SetNotice(why);
		return;
	}
	thegame->command = command;
	if(command != 'M' && command != 'F')
		return;
	//if only one piece can do it, there's no need to pick it
	base* only = nullptr;
	int count = 0;
	for(base* obj : thegame->objects)
	{
		if(obj->c == thegame->playerColor && obj->m->modelNum == (command == 'M' ? 4 : 3) && obj->wait == 0)
		{
			only = obj;
			++count;
		}
	}
	if(count == 1)
		thegame->sel1 = only;
}

GameInputHandler::GameInputHandler(Game* g, NetworkClient* c) : InputHandler(g, c)
{
}

GameInputHandler::~GameInputHandler()
{
}

// Move or fire: first the walker or turret, unless there's only one, and then where to.
// The server has the last word, so it's asked even if it's going to say no: it knows why.
static void PickPiece(Game* thegame, NetworkClient* Client, base* tile)
{
	const bool move = (thegame->command == 'M');
	base* item = getItem(thegame, tile->i, tile->p);
	if(item && item->c == thegame->playerColor && item->m->modelNum == (move ? 4 : 3))
	{
		if(item->wait == 0)
			thegame->sel1 = item;
		else if(move)
			thegame->messages.SetNotice("That walker has already moved this turn.");
		else
			thegame->messages.SetNotice("That turret can fire again in " + toString(item->wait) + (item->wait == 1 ? " turn." : " turns."));
		return;
	}
	base* from = thegame->sel1;
	if(from == nullptr)
	{
		thegame->messages.SetNotice(move ? "Pick one of your own walkers first." : "Pick one of your own turrets first.");
		return;
	}
	bool allowed;
	if(move)
	{
		MoveItem mi = { static_cast<uint8_t>(from->i), static_cast<uint8_t>(from->p), static_cast<uint8_t>(tile->i), static_cast<uint8_t>(tile->p) };
		Client->SendComreg(ctMOVE, &mi, sizeof(mi));
		allowed = MayMove(thegame, from, tile);
	}
	else
	{
		FireItem fi = { static_cast<uint8_t>(from->i), static_cast<uint8_t>(from->p), static_cast<uint8_t>(tile->i), static_cast<uint8_t>(tile->p) };
		Client->SendComreg(ctFIRE, &fi, sizeof(fi));
		allowed = (item && MayFire(thegame, from, item));
	}
	if(allowed)
	{
		thegame->command = ' ';
		thegame->sel1 = nullptr;
	}
}

void GameInputHandler::handleMouseClick(InputEvent e)
{
	int i, p;
	if(!getHovered(thegame, i, p))
		return;
	base* tile = getHexagon(thegame, i, p);
	const char command = thegame->command;
	if(command == 'M' || command == 'F')
	{
		PickPiece(thegame, Client, tile);
		return;
	}
	if(command == 'S')
	{
		SellItem si = { static_cast<uint8_t>(i), static_cast<uint8_t>(p) };
		Client->SendComreg(ctSELL, &si, sizeof(si));
		//after something that can't be sold, they can pick another
		if(SalePrice(thegame, getItem(thegame, i, p)) > 0)
			thegame->command = ' ';
		return;
	}
	if(command == 'B' || command == 'W' || command == 'T')
	{
		SendBuy(Client, command == 'B' ? itBASE : command == 'W' ? itWALKER : itTURRET, tile);
		//after a tile that won't do, they can pick another
		if(tile->c == thegame->playerColor && getItem(thegame, i, p) == nullptr)
			thegame->command = ' ';
		return;
	}
	GrabTile gt = { static_cast<uint8_t>(i), static_cast<uint8_t>(p), static_cast<uint8_t>(thegame->playerColor) };
	Client->SendComreg(ctGRAB, &gt, sizeof(gt));
}

void GameInputHandler::handleButtonPress(InputEvent e)
{
	if(handleTyping(e))
		return;
	const char key = static_cast<char>(toupper(static_cast<unsigned char>(e.getPressed())));
	switch(key)
	{
	case (char)27:	//escape
		thegame->over = true;
		break;
	case 'B':
	case 'W':
	case 'T':
	case 'M':
	case 'F':
	case 'S':
		SetCommand(thegame, key);
		break;
	case ' ':
		Client->SendComreg(ctENDTURN);
		thegame->command = ' ';
		thegame->sel1 = nullptr;
		break;
	}
}
}
