#include <iostream>

#include "server.h"
#include "rotator.h"
using namespace std;

void nextTurn(server* Server);
base* getHexagon(Game* thegame, int i, int p);
base* stronger(base* a, base* b);
bool next(Game* thegame, color c, int i, int p);
base* getItem(Game* thegame, int i, int p);
void recalculateMoney(player& p, server* Server);
string toString(int);

static void SendCredits(server* Server, unsigned int clientNum, const player& p)
{
	CreditsInfo ci = { p.credits };
	Server->SendComreg(clientNum, ctCREDITS, &ci, sizeof(ci));
}

static void EndTurn(unsigned int clientNum, server* Server)
{
	Game* thegame = Server->getGame();
	player& current = thegame->players[thegame->turn - 1];
	recalculateMoney(current, Server);
	if (current.credits < 1)
	{
		Server->Send("Game over for you.", clientNum);
		current.active = false;
	}
	else
		SendCredits(Server, clientNum, current);
	string msg = "player";
	msg += ((thegame->turn) - 1) + " has ended their turn.";
	Server->Broadcast(msg);
	nextTurn(Server);
}

static void Grab(const GrabTile& gt, unsigned int clientNum, server* Server)
{
	Game* thegame = Server->getGame();
	player& current = thegame->players[thegame->turn - 1];
	base* hex = getHexagon(thegame, gt.i, gt.p);
	//make sure it's on the board, not taken, next to the player's land and the player has enough credits to buy
	if (hex && hex->c == white && next(thegame, current.c, gt.i, gt.p) && PLOTPRICE < current.credits)
	{
		current.credits -= PLOTPRICE;
		hex->c = current.c;
		SendCredits(Server, clientNum, current);
		GrabTile grabbed = { gt.i, gt.p, static_cast<uint8_t>(current.c) };
		Server->BroadcastComreg(ctGRAB, &grabbed, sizeof(grabbed));
	}
	else
		Server->Send("Either you're broke, that land is already occupied or it's out of range.", clientNum);
}

static void Move(const MoveItem& mi, unsigned int clientNum, server* Server)
{
	Game* thegame = Server->getGame();
	player& current = thegame->players[thegame->turn - 1];
	base* item = getItem(thegame, mi.fromI, mi.fromP);
	//make sure there's something there to move
	if (!item)
	{
		Server->Send("There's nothing to move at that location.", clientNum);
		return;
	}
	//make sure the player owns the first coords
	if (current.c != item->c)
	{
		Server->Send("You do not own that!", clientNum);
		return;
	}
	base* hex = getHexagon(thegame, mi.toI, mi.toP);
	base* other = getItem(thegame, mi.toI, mi.toP);
	//if it's off the board, or there's something else there
	if (!hex || (other && (stronger(item, other) != item || other->c == current.c || current.credits <= PLOTPRICE)))
	{
		Server->Send("You cannot move that object to that location.", clientNum);
		return;
	}
	item->i = hex->i;
	item->p = hex->p;
	item->x = hex->x;
	item->z = hex->z;
	cout << "Player" << thegame->turn << " has moved a " << item->_type << "." << endl;
	//if the player doesn't own the second coords
	if (current.c != hex->c)
		current.credits -= PLOTPRICE;
	SendCredits(Server, clientNum, current);
	//player is implied by color of object moved, no need to send
	Server->BroadcastComreg(ctMOVE, &mi, sizeof(mi));
}

static void Buy(const BuyItem& bi, unsigned int clientNum, server* Server)
{
	Game* thegame = Server->getGame();
	player& current = thegame->players[thegame->turn - 1];
	int price;
	string name;
	switch (bi.item)
	{
	case itBASE:	price = BASEPRICE;		name = "base";		break;
	case itTURRET:	price = TURRETPRICE;	name = "turret";	break;
	case itWALKER:	price = WALKERPRICE;	name = "walker";	break;
	default:
		ConsoleLog(lWARN, "Player %u tried to buy something that doesn't exist (%u).", clientNum + 1, bi.item);
		return;
	}
	if (price > current.credits)
	{
		Server->Send("You do not have enough money (" + toString(current.credits) + " credits)", clientNum);
		return;
	}
	base* hex = getHexagon(thegame, bi.i, bi.p);
	//make sure the player owns it, and make sure there's nothing on it
	if (!hex || hex->c != current.c || getItem(thegame, bi.i, bi.p))
	{
		Server->Send("You cannot put anything there.", clientNum);
		return;
	}
	current.credits -= price;
	SendCredits(Server, clientNum, current);
	//player is implied by the color of the hexagon, no need to send that info
	Server->BroadcastComreg(ctBUY, &bi, sizeof(bi));
	cout << "Player" << thegame->turn << " has bought a " << name << "." << endl;
	thegame->objects.push_back(new rotator(hex->x, hex->z, current.c, bi.i, bi.p, name));
}

static void PickColor(const ColorChoice& cc, unsigned int clientNum, server* Server)
{
	static const string colors[] = { "white", "red", "green", "blue", "yellow", "orange", "cyan" };
	Game* thegame = Server->getGame();
	if (cc.color < red || cc.color > cyan)
	{
		ConsoleLog(lWARN, "Player %u asked for a color that doesn't exist (%u).", clientNum + 1, cc.color);
		return;
	}
	for (int i = 0; i < thegame->playerNum; ++i)
	{
		if (thegame->players[i].active && thegame->players[i].c == cc.color)
		{
			Server->SendComreg(clientNum, ctCOLORTAKEN, &cc, sizeof(cc));
			return;
		}
	}
	thegame->players[clientNum].c = (color)cc.color;
	Server->SendComreg(clientNum, ctCOLORGRANTED, &cc, sizeof(cc));
	Server->BroadcastComreg(ctCOLORTAKEN, &cc, sizeof(cc));
	cout << colors[cc.color] << " has been selected" << endl;
}

// Hands a comreg to its function, unless its payload is too short.
template <typename T>
static void Handle(const LinkEntry& link, unsigned int clientNum, server* Server, void (*handler)(const T&, unsigned int, server*))
{
	if (const T* comreg = link.As<T>())
		handler(*comreg, clientNum, Server);
	else
		ConsoleLog(lWARN, "Ignoring a %s from player %u that is too short.", ComregTypeName(link.header.linkType), clientNum + 1);
}

// What a seated player asked for.
void doAction(const LinkEntry& link, unsigned int clientNum, server* Server)
{
	switch (link.header.linkType)
	{
	case ctCHOOSECOLOR:
		Handle<ColorChoice>(link, clientNum, Server, PickColor);
		break;
	case ctGRAB:
		Handle<GrabTile>(link, clientNum, Server, Grab);
		break;
	case ctBUY:
		Handle<BuyItem>(link, clientNum, Server, Buy);
		break;
	case ctMOVE:
		Handle<MoveItem>(link, clientNum, Server, Move);
		break;
	case ctENDTURN:
		EndTurn(clientNum, Server);
		break;
	default:
		ConsoleLog(lWARN, "Ignoring an unexpected message of type %s.", ComregTypeName(link.header.linkType));
		break;
	}
}
