#include "NetworkMessage.h"
#include "common.h"
#include "game.h"
#include "outpost.h"
using namespace std;

namespace client
{

base* getHexagon(Game* thegame, int i, int p);
MODEL* GetModel(Game* thegame, int modelNum);
base* getItem(Game* thegame, int i, int p);
void InitGame(Game* thegame, int playerNum, int rings);
void SetupMenu(Game* thegame);

static void ColorGranted(Game* thegame, const ColorChoice& cc)
{
	if(cc.color >= red && cc.color <= cyan)
		thegame->playerColor = (color)cc.color;
}

static void ColorTaken(Game* thegame, const ColorChoice& cc)
{
	//the menu's tiles are the colors in order, without white
	if(base* tile = getHexagon(thegame, 0, cc.color - 1))
		thegame->RemoveObj(tile);
}

static void Setup(Game* thegame, const BoardSetup& bs)
{
	thegame->CleanObjs();
	InitGame(thegame, bs.playerCount, bs.rings);
}

static void Grab(Game* thegame, const GrabTile& gt)
{
	base* hex = getHexagon(thegame, gt.i, gt.p);
	if(hex && gt.color <= cyan)
		hex->c = (color)gt.color;
}

static void Buy(Game* thegame, const BuyItem& bi)
{
	base* hex = getHexagon(thegame, bi.i, bi.p);
	if(hex == nullptr)
		return;
	switch(bi.item)
	{
	case itBASE:
		thegame->objects.push_back(new outpost(hex->x, hex->y, hex->z, 0.3f, hex->c, GetModel(thegame, 2), bi.i, bi.p));
		break;
	case itWALKER:
		thegame->objects.push_back(new rotator(hex->x, hex->y, hex->z, 0.3f, hex->c, GetModel(thegame, 4), bi.i, bi.p));
		break;
	case itTURRET:
		thegame->objects.push_back(new rotator(hex->x, hex->y, hex->z, 0.7f, hex->c, GetModel(thegame, 3), bi.i, bi.p));
		break;
	}
}

static void Move(Game* thegame, const MoveItem& mi)
{
	base* item = getItem(thegame, mi.fromI, mi.fromP);
	base* hex = getHexagon(thegame, mi.toI, mi.toP);
	if(!(item && hex))
		return;
	//the server only allows a move onto a piece that loses to this one
	base* beaten = getItem(thegame, mi.toI, mi.toP);
	if(beaten != item)
		thegame->RemoveObj(beaten);
	item->i = mi.toI;
	item->p = mi.toP;
	item->x = hex->x;
	item->z = hex->z;
	hex->c = item->c;
}

static void Fire(Game* thegame, const FireItem& fi)
{
	thegame->RemoveObj(getItem(thegame, fi.toI, fi.toP));
}

static void Sold(Game* thegame, const SoldItem& si)
{
	thegame->RemoveObj(getItem(thegame, si.i, si.p));
}

static void Credits(Game* thegame, const CreditsInfo& ci)
{
	thegame->credits = ci.credits;
}

// Hands a comreg to its function, unless its payload is too short.
template <typename T>
static void Handle(Game* thegame, const LinkEntry& link, void (*handler)(Game*, const T&))
{
	if(const T* comreg = link.As<T>())
		handler(thegame, *comreg);
	else
		FileLog(lWARN, "Ignoring a %s that is too short.", ComregTypeName(link.header.linkType));
}

// What the server says has happened.
void doAction(Game* thegame, const LinkEntry& link)
{
	switch(link.header.linkType)
	{
	case ctSTRING:
		if(!link.bytes.empty())
			thegame->messages.AddMessage(link.AsString(), 5.0f);
		break;
	case ctMENU:
		//there can be an old board or menu if we've reconnected
		thegame->CleanObjs();
		thegame->setup = false;
		thegame->playerColor = white;
		thegame->messages.AddMessage("Pick your color", 5.0f);
		SetupMenu(thegame);			//sets up a list of colored tiles for the user to pick their color
		break;
	case ctCOLORGRANTED:
		Handle<ColorChoice>(thegame, link, ColorGranted);
		break;
	case ctCOLORTAKEN:
		Handle<ColorChoice>(thegame, link, ColorTaken);
		break;
	case ctSETUP:
		Handle<BoardSetup>(thegame, link, Setup);
		break;
	case ctPLAY:
		thegame->setup = true;
		break;
	case ctGRAB:
		Handle<GrabTile>(thegame, link, Grab);
		break;
	case ctBUY:
		Handle<BuyItem>(thegame, link, Buy);
		break;
	case ctMOVE:
		Handle<MoveItem>(thegame, link, Move);
		break;
	case ctFIRE:
		Handle<FireItem>(thegame, link, Fire);
		break;
	case ctSOLD:
		Handle<SoldItem>(thegame, link, Sold);
		break;
	case ctCREDITS:
		Handle<CreditsInfo>(thegame, link, Credits);
		break;
	default:
		FileLog(lWARN, "Ignoring an unexpected message of type %s.", ComregTypeName(link.header.linkType));
		break;
	}
}
}
