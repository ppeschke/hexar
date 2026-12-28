#include <iostream>

#include "server.h"
#include "rotator.h"
using namespace std;

void nextTurn(server* Server);
void CheckLand(server* Server, color c);
bool nextTo(base* a, base* b);
base* getHexagon(Game* thegame, int i, int p);
bool Locked(Game* thegame, base* tile);
int SalePrice(const base* obj);
void Sell(player& p, base* obj, server* Server);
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
	SendCredits(Server, clientNum, current);
	Server->Broadcast(Server->PlayerName(clientNum) + " has ended their turn.");
	nextTurn(Server);
}

// Whether it's this player's turn. Tells them if it isn't.
static bool MayAct(unsigned int clientNum, server* Server)
{
	Game* thegame = Server->getGame();
	if (thegame->over)
		Server->Send("There's no game going on right now.", clientNum);
	else if (thegame->turn - 1 != static_cast<int>(clientNum))
		Server->Send("It's " + Server->PlayerName(thegame->turn - 1) + "'s turn, not yours.", clientNum);
	else
		return true;
	return false;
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
	if (item->_type != "walker")
	{
		Server->Send("Only walkers can move.", clientNum);
		return;
	}
	base* hex = getHexagon(thegame, mi.toI, mi.toP);
	base* other = getItem(thegame, mi.toI, mi.toP);
	//if it's off the board, or there's something there that it can't beat
	if (!hex || (other && (other->_type == "base" || other->c == current.c)))
	{
		Server->Send("You cannot move that object to that location.", clientNum);
		return;
	}
	if (item->moved)
	{
		Server->Send("That walker has already moved this turn.", clientNum);
		return;
	}
	if (!nextTo(item, hex))
	{
		Server->Send("Walkers can only move one space.", clientNum);
		return;
	}
	if (hex->c != current.c && Locked(thegame, hex))
	{
		Server->Send("That land is locked until the base there is destroyed.", clientNum);
		return;
	}
	item->moved = true;
	cout << "Player" << thegame->turn << " has moved a " << item->_type;
	if (other)
	{
		//a walker beats turrets and other walkers; the clients take it off the board themselves
		cout << ", beating a " << other->_type;
		thegame->objects.remove(other);
		delete other;
	}
	cout << "." << endl;
	item->i = hex->i;
	item->p = hex->p;
	item->x = hex->x;
	item->z = hex->z;
	//whoever owned it, the land is theirs now, for free
	color before = hex->c;
	hex->c = current.c;
	//player is implied by color of object moved, no need to send
	Server->BroadcastComreg(ctMOVE, &mi, sizeof(mi));
	if (before != white && before != current.c)
		CheckLand(Server, before);
}

static void Fire(const FireItem& fi, unsigned int clientNum, server* Server)
{
	Game* thegame = Server->getGame();
	player& current = thegame->players[thegame->turn - 1];
	base* turret = getItem(thegame, fi.fromI, fi.fromP);
	base* target = getItem(thegame, fi.toI, fi.toP);
	if (!turret || turret->_type != "turret" || turret->c != current.c)
	{
		Server->Send("You need one of your own turrets to fire.", clientNum);
		return;
	}
	if (turret->cooldown > 0)
	{
		Server->Send("That turret can fire again in " + toString(turret->cooldown) + (turret->cooldown == 1 ? " turn." : " turns."), clientNum);
		return;
	}
	if (!target || target->c == current.c)
	{
		Server->Send("There's no enemy to fire at there.", clientNum);
		return;
	}
	if (TilesApart(thegame->boardsize, turret->i, turret->p, target->i, target->p) > TURRETRANGE)
	{
		Server->Send("That's too far away. Turrets can fire " + toString(TURRETRANGE) + " tiles.", clientNum);
		return;
	}
	turret->cooldown = TURRETCOOLDOWN;
	cout << "Player" << thegame->turn << " has destroyed a " << target->_type << "." << endl;
	Server->BroadcastComreg(ctFIRE, &fi, sizeof(fi));
	thegame->objects.remove(target);
	delete target;
}

static void SellOwn(const SellItem& si, unsigned int clientNum, server* Server)
{
	Game* thegame = Server->getGame();
	player& current = thegame->players[thegame->turn - 1];
	base* item = getItem(thegame, si.i, si.p);
	if (!item || item->c != current.c || SalePrice(item) == 0)
	{
		Server->Send("You can only sell your own pieces.", clientNum);
		return;
	}
	const string sold = "a " + item->_type + " for " + toString(SalePrice(item)) + " credits.";
	Sell(current, item, Server);
	SendCredits(Server, clientNum, current);
	Server->Broadcast(ColorName(current.c) + " has sold " + sold);
	cout << "Player" << thegame->turn << " has sold " << sold << endl;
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
	base* item = new rotator(hex->x, hex->z, current.c, bi.i, bi.p, name);
	if (bi.item == itTURRET)
		item->cooldown = TURRETCOOLDOWN;	//so the others get a chance to deal with it before it fires
	thegame->objects.push_back(item);
}

static void PickColor(const ColorChoice& cc, unsigned int clientNum, server* Server)
{
	static const string colors[] = { "white", "red", "green", "blue", "yellow", "orange", "cyan" };
	Game* thegame = Server->getGame();
	if (!thegame->objects.empty())
		return;	//the game has started, so it's too late
	if (cc.color < red || cc.color > cyan)
	{
		ConsoleLog(lWARN, "Player %u asked for a color that doesn't exist (%u).", clientNum + 1, cc.color);
		return;
	}
	for (int i = 0; i < thegame->playerNum; ++i)
	{
		if (thegame->players[i].c == cc.color)
		{
			Server->Send(ColorName((color)cc.color) + " is already taken.", clientNum);
			return;
		}
	}
	thegame->players[clientNum].c = (color)cc.color;
	Server->SendComreg(clientNum, ctCOLORGRANTED, &cc, sizeof(cc));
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
		if (MayAct(clientNum, Server))
			Handle<GrabTile>(link, clientNum, Server, Grab);
		break;
	case ctBUY:
		if (MayAct(clientNum, Server))
			Handle<BuyItem>(link, clientNum, Server, Buy);
		break;
	case ctMOVE:
		if (MayAct(clientNum, Server))
			Handle<MoveItem>(link, clientNum, Server, Move);
		break;
	case ctFIRE:
		if (MayAct(clientNum, Server))
			Handle<FireItem>(link, clientNum, Server, Fire);
		break;
	case ctSELL:
		if (MayAct(clientNum, Server))
			Handle<SellItem>(link, clientNum, Server, SellOwn);
		break;
	case ctENDTURN:
		if (MayAct(clientNum, Server))
			EndTurn(clientNum, Server);
		break;
	default:
		ConsoleLog(lWARN, "Ignoring an unexpected message of type %s.", ComregTypeName(link.header.linkType));
		break;
	}
}
