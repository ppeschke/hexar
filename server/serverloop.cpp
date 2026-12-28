#include <iostream>
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "serverloop.h"
#include "server.h"
#include "hexagon.h"
#include "rotator.h"
#include "common.h"
using namespace std;

void play_game(server* Server);
void nextTurn(server* Server);
base* getHexagon(Game* thegame, int i, int p);
float distance(float x1, float y1, float x2, float y2);
bool nextTo(base* a, base* b);
base* getHexagon(Game* thegame, int i, int p);
int TilesApart(Game* thegame, int i1, int p1, int i2, int p2);
bool next(Game* thegame, color c, int i, int p);
base* getItem(Game* thegame, int i, int p);
string toString(int);

// Where a player (from 1) starts: a corner of the board, spread out as evenly as the number of players allows.
static void StartingCorner(int player, int playerNum, int boardsize, int& i, int& p)
{
	const int middle = boardsize - 1, last = boardsize * 2 - 2;
	//the corners, going around the board
	const int corners[6][2] = { {0, 0}, {0, middle}, {middle, last}, {last, middle}, {last, 0}, {middle, 0} };
	static const int order[6][6] = {
		{ 0 },
		{ 0, 3 },				//opposite each other
		{ 0, 2, 4 },			//every other corner
		{ 0, 1, 3, 4 },			//two opposite sides
		{ 0, 1, 2, 3, 4 },
		{ 0, 1, 2, 3, 4, 5 },
	};
	const int* corner = corners[order[playerNum - 1][player - 1]];
	i = corner[0];
	p = corner[1];
}

bool RunServer(int seats)
{
	server Server(static_cast<unsigned short>(seats));
	if (!Server.isRunning())
	{
		return false;
	}
	Game* thegame = Server.getGame();
	const int boardsize = thegame->boardsize;
	bool picked = false;	//indicates if they've picked their colors
	
	cout << "waiting for " << thegame->playerNum << " players to connect" << endl;
	while (Server.ActiveClients() < Server.MaxClients() && Server.isRunning())
	{
		Server.handleMessages();
	}
	Server.handleMessages();
	if (!Server.isRunning())
	{
		if (WaitForQuit(0))
			return true;	//the program is ending
		cout << "ERROR: Out of connection phase, and server is no longer running." << endl;
		return false;
	}
	Server.CloseSeats();
	cout << "All clients connected... sending menu command" << endl;
	Server.BroadcastComreg(ctMENU);
	//setup phase
	while(!picked && Server.isRunning())
	{
		Server.handleMessages();
		picked = true;
		for(int i = 0; i < thegame->playerNum; ++i)
		{
			if(thegame->players[i].c == white)
				picked = false;
		}
	}
	if(!Server.isRunning())
		return true;	//everyone has left, or the program is ending
	cout << "Setting up the board...";
	/*general board setup block*/
	{
		int count = boardsize;
		float x, rx, rz;
		rx = 0.0f + 1.5f * (boardsize - 1);
		rz = 0.0f - 2.0f * (boardsize - 1);
		base* temp;
		for(int i = 0; i < boardsize * 2 - 1; ++i)
		{
			x = rx;
			for(int p = 0; p < count; ++p)
			{
				temp = new hexagon(x, rz, white, i, p);
				thegame->objects.insert(thegame->objects.end(), temp);
				x -= 2.5;
			}
			count += (i + 1 < boardsize ? 1 : -1);
			rx = rx + (i + 1 < boardsize? 1.5f : -1.5f);
			rz += 2.0;
		}
	}

	BoardSetup bs = { static_cast<uint8_t>(thegame->playerNum), static_cast<uint8_t>(boardsize) };
	Server.BroadcastComreg(ctSETUP, &bs, sizeof(bs));
	cout << "done." << endl;

	cout << "Giving out land...";
	int i, p;
	base* temp;
	for(int j = 1; j <= thegame->playerNum; ++j)
	{
		StartingCorner(j, thegame->playerNum, boardsize, i, p);
		for(base* tile : thegame->objects)
		{
			if(tile->_type != "hexagon" || TilesApart(thegame, i, p, tile->i, tile->p) > BASERADIUS)
				continue;
			tile->c = thegame->players[j - 1].c;
			GrabTile gt = { static_cast<uint8_t>(tile->i), static_cast<uint8_t>(tile->p), static_cast<uint8_t>(tile->c) };
			Server.BroadcastComreg(ctGRAB, &gt, sizeof(gt));
		}
		BuyItem bi = { itBASE, static_cast<uint8_t>(i), static_cast<uint8_t>(p) };
		Server.BroadcastComreg(ctBUY, &bi, sizeof(bi));
		base* hex = getHexagon(thegame, i, p);
		temp = new rotator(hex->x, hex->z, hex->c, i, p, "base");
		thegame->objects.insert(thegame->objects.end(), temp);
	}
	for (int j = 0; j < Server.MaxClients(); ++j)
	{
		thegame->players[j].credits = 88;
	}
	CreditsInfo ci = { 88 };
	Server.BroadcastComreg(ctCREDITS, &ci, sizeof(ci));
	cout << "done." << endl;
	
	play_game(&Server);
	
	//remain active until last player has left, then shut down the server
	while(!Server.empty() && !WaitForQuit(0))
	{
		Server.handleMessages();
	}
	
	return true;
}

void play_game(server* Server)
{
	Game* thegame = Server->getGame();
	thegame->over = false;
	Server->BroadcastComreg(ctPLAY);
	thegame->turn = thegame->playerNum;	//so the first turn goes to player 1
	nextTurn(Server);
	while(!thegame->over && Server->isRunning())
		Server->handleMessages();
}

static int ActivePlayers(Game* thegame)
{
	int actives = 0;
	for(int i = 0; i < thegame->playerNum; ++i)
	{
		if(thegame->players[i].active)
			++actives;
	}
	return actives;
}

// A game ends when one player is left. Someone playing alone can go on as long as they like.
static bool EnoughPlayers(Game* thegame)
{
	return ActivePlayers(thegame) >= (thegame->playerNum > 1 ? 2 : 1);
}

static string TurnText(server* Server)
{
	int seat = Server->getGame()->turn - 1;
	string text = "It's " + Server->PlayerName(seat) + "'s turn.";
	if(!Server->Connected(seat))
		text += " Waiting for them to reconnect.";
	return text;
}

// Passes the turn to the next player who is still in the game, or ends the game.
void nextTurn(server* Server)
{
	Game* thegame = Server->getGame();
	if(!EnoughPlayers(thegame))
	{
		thegame->over = true;
		string msg = "The game is over.";
		for(int i = 0; i < thegame->playerNum; ++i)
		{
			if(thegame->players[i].active)
				msg += " " + ColorName(thegame->players[i].c) + " wins!";
		}
		Server->Broadcast(msg);
		cout << msg << endl;
		return;
	}
	do
	{
		thegame->turn = thegame->turn % thegame->playerNum + 1;
	} while(!thegame->players[thegame->turn - 1].active);
	for(base* obj : thegame->objects)
	{
		obj->moved = false;
		if(obj->cooldown > 0 && obj->c == thegame->players[thegame->turn - 1].c)
			--obj->cooldown;
	}
	Server->Broadcast(TurnText(Server));
	cout << "It's Player" << thegame->turn << "'s turn." << endl;
}

// Puts whoever has this color out of the game if they have no land left. That can end the game.
void CheckLand(server* Server, color c)
{
	Game* thegame = Server->getGame();
	for(base* obj : thegame->objects)
	{
		if(obj->_type == "hexagon" && obj->c == c)
			return;
	}
	for(int i = 0; i < thegame->playerNum; ++i)
	{
		player& p = thegame->players[i];
		if(p.c != c || !p.active)
			continue;
		p.credits = 0;
		p.active = false;
		CreditsInfo ci = { 0 };
		Server->SendComreg(i, ctCREDITS, &ci, sizeof(ci));
		Server->Broadcast(Server->PlayerName(i) + " has lost all their land and is out of the game.");
		cout << "Player" << i + 1 << " has lost all their land." << endl;
		if(!EnoughPlayers(thegame))
			nextTurn(Server);	//ends the game
	}
}

// Sends a player who has come back everything they need to carry on: their client may have been restarted.
void CatchUp(server* Server, int seat)
{
	Game* thegame = Server->getGame();
	const player& p = thegame->players[seat];
	ColorChoice own = { static_cast<uint8_t>(p.c) };
	if(thegame->objects.empty())	//still picking colors
	{
		Server->SendComreg(seat, ctMENU);
		if(p.c != white)
			Server->SendComreg(seat, ctCOLORGRANTED, &own, sizeof(own));
		for(int i = 0; i < thegame->playerNum; ++i)
		{
			ColorChoice taken = { static_cast<uint8_t>(thegame->players[i].c) };
			if(taken.color != white)
				Server->SendComreg(seat, ctCOLORTAKEN, &taken, sizeof(taken));
		}
		return;
	}

	Server->SendComreg(seat, ctCOLORGRANTED, &own, sizeof(own));
	BoardSetup bs = { static_cast<uint8_t>(thegame->playerNum), static_cast<uint8_t>(thegame->boardsize) };
	Server->SendComreg(seat, ctSETUP, &bs, sizeof(bs));
	//the tiles come first in the list, so each has its owner's color before a piece on it takes that color
	for(base* obj : thegame->objects)
	{
		uint8_t i = static_cast<uint8_t>(obj->i), p = static_cast<uint8_t>(obj->p);
		if(obj->_type != "hexagon")
		{
			ItemType type = (obj->_type == "turret" ? itTURRET : (obj->_type == "walker" ? itWALKER : itBASE));
			BuyItem bi = { type, i, p };
			Server->SendComreg(seat, ctBUY, &bi, sizeof(bi));
		}
		else if(obj->c != white)
		{
			GrabTile gt = { i, p, static_cast<uint8_t>(obj->c) };
			Server->SendComreg(seat, ctGRAB, &gt, sizeof(gt));
		}
	}
	CreditsInfo ci = { p.credits };
	Server->SendComreg(seat, ctCREDITS, &ci, sizeof(ci));
	Server->SendComreg(seat, ctPLAY);
	Server->Send(thegame->over ? "The game is over." : TurnText(Server), seat);
}

static int Upkeep(const base* obj)
{
	return obj->_type == "walker" ? WALKERREQ : (obj->_type == "turret" ? TURRETREQ : 0);
}

// Sells the piece that costs the player whose turn it is the most upkeep, or the one furthest from their
// starting corner if several cost the same. They get half its price, and don't pay its upkeep this turn.
// False if they have nothing to sell.
static bool SellPiece(player& p, server* Server)
{
	Game* thegame = Server->getGame();
	int i, j;
	StartingCorner(thegame->turn, thegame->playerNum, thegame->boardsize, i, j);
	base* worst = nullptr;
	int apart = 0;
	for(base* obj : thegame->objects)
	{
		if(obj->c != p.c || Upkeep(obj) == 0)
			continue;
		int away = TilesApart(thegame, i, j, obj->i, obj->p);
		if(!worst || Upkeep(obj) > Upkeep(worst) || (Upkeep(obj) == Upkeep(worst) && away > apart))
		{
			worst = obj;
			apart = away;
		}
	}
	if(!worst)
		return false;

	int price = (worst->_type == "walker" ? WALKERPRICE : TURRETPRICE) / 2;
	p.credits += price + Upkeep(worst);
	SoldItem si = { static_cast<uint8_t>(worst->i), static_cast<uint8_t>(worst->p) };
	Server->BroadcastComreg(ctSOLD, &si, sizeof(si));
	Server->Broadcast(ColorName(p.c) + " can't pay the upkeep, so a " + worst->_type + " was sold for " + toString(price) + " credits.");
	cout << "Player" << thegame->turn << " had to sell a " << worst->_type << "." << endl;
	thegame->objects.remove(worst);
	delete worst;
	return true;
}

// Income and upkeep for the player whose turn it is. If they can't pay it all, pieces are sold until they can.
void recalculateMoney(player& p, server* Server)
{
	for(base* obj : Server->getGame()->objects)
	{
		if(obj->c != p.c)
			continue;
		if(obj->_type == "hexagon")
			p.credits += PLOTREVENUE;
		else if(obj->_type == "base")
			p.credits += BASEREVENUE;
		else
			p.credits -= Upkeep(obj);
	}
	while(p.credits < 0 && SellPiece(p, Server))
		;
}

float distance(float x1, float y1, float x2, float y2)
{
	return static_cast<float>(sqrt(pow(y2 - y1, 2) + pow(x2 - x1, 2)));
}

bool nextTo(base* a, base* b)
{
	return distance(a->x, a->z, b->x, b->z) < 3.0f;
}

base* getHexagon(Game* thegame, int i, int p)
{
	for(list<base*>::iterator index = thegame->objects.begin(); index != thegame->objects.end(); ++index)
	{
		if((*index)->coords(i, p))
			return (*index);
	}
	return NULL;
}

base* getItem(Game* thegame, int i, int p)
{
	for(list<base*>::reverse_iterator rindex = thegame->objects.rbegin(); rindex != thegame->objects.rend(); ++rindex)
	{
		if((*rindex)->rcoords(i, p))
			return (*rindex);
	}
	return NULL;
}

bool next(Game* thegame, color c, int i, int p)
{
	list<base*> hexs;
	base* temp = getHexagon(thegame, i, p);
	for(list<base*>::iterator index = thegame->objects.begin(); index != thegame->objects.end(); ++index)
	{
		if(nextTo(temp, (*index)) && (*index)->c == c)
			return true;
	}
	return false;
}

// How many steps it takes to get from one tile to another.
int TilesApart(Game* thegame, int i1, int p1, int i2, int p2)
{
	//Up to the middle row, each row starts half a tile before the last one, and after it half a tile later.
	//Taking that out of p leaves columns that run straight across all the rows.
	const int middle = thegame->boardsize - 1;
	const int rows = i2 - i1;
	const int columns = (p2 - min(i2, middle)) - (p1 - min(i1, middle));
	return (abs(rows) + abs(columns) + abs(rows + columns)) / 2;
}

// Whether a base protects this tile: one of the tile owner's own, close enough. Nobody can take it until the base is gone.
bool Locked(Game* thegame, base* tile)
{
	for(base* obj : thegame->objects)
	{
		if(obj->_type == "base" && obj->c == tile->c && TilesApart(thegame, obj->i, obj->p, tile->i, tile->p) <= BASERADIUS)
			return true;
	}
	return false;
}

string toString(int i)
{
	char temp[10];
	_itoa_s(i, temp, 10);
	return (string)temp;
}
