#include "NetworkMessage.h"
#include "common.h"
#include "game.h"
#include "outpost.h"
#include "audio.h"
using namespace std;

namespace client
{

base* getHexagon(Game* thegame, int i, int p);
MODEL* GetModel(Game* thegame, int modelNum);
base* getItem(Game* thegame, int i, int p);
void InitGame(Game* thegame, int playerNum, int rings);

static void ColorGranted(Game* thegame, const ColorChoice& cc)
{
	if(cc.color >= red && cc.color <= cyan)
		thegame->playerColor = (color)cc.color;
}

static void Status(Game* thegame, const GameStatus& status)
{
	if(status.playerCount > MAX_PLAYERS)
		return;
	if(status.turn != thegame->status.turn)
	{
		//whatever was picked was for the turn before
		thegame->command = ' ';
		thegame->sel1 = nullptr;
		thegame->messages.SetNotice("");
	}
	thegame->status = status;
}

static void Wait(Game* thegame, const PieceWait& pw)
{
	if(base* item = getItem(thegame, pw.i, pw.p))
		item->wait = pw.turns;
}

static void Setup(Game* thegame, const BoardSetup& bs)
{
	thegame->menu = false;
	thegame->setup = false;	//until ctPLAY: what comes before it is what's already on the board
	thegame->CleanObjs();
	InitGame(thegame, bs.playerCount, bs.rings);
}

static void Grab(Game* thegame, const GrabTile& gt)
{
	base* hex = getHexagon(thegame, gt.i, gt.p);
	if(hex && gt.color <= cyan)
	{
		hex->c = (color)gt.color;
		if(thegame->setup)
			PlayPurchase();
	}
}

static void Buy(Game* thegame, const BuyItem& bi)
{
	base* hex = getHexagon(thegame, bi.i, bi.p);
	if(hex == nullptr)
		return;
	if(thegame->setup)
	{
		static const char* names[] = { "White", "Red", "Green", "Blue", "Yellow", "Orange", "Cyan" };
		const char* item = (bi.item == itBASE ? "base" : bi.item == itWALKER ? "walker" : "turret");
		thegame->messages.AddMessage(string(names[hex->c]) + " bought a " + item + ".");
		PlayPurchase();
	}
	switch(bi.item)
	{
	case itBASE:
		thegame->objects.push_back(new outpost(hex->x, hex->y, hex->z, 0.37f, hex->c, GetModel(thegame, 2), bi.i, bi.p));
		break;
	case itWALKER:
		thegame->objects.push_back(new rotator(hex->x, hex->y, hex->z, 0.36f, hex->c, GetModel(thegame, 4), bi.i, bi.p));
		break;
	case itTURRET:
		thegame->objects.push_back(new rotator(hex->x, hex->y, hex->z, 1.3f, hex->c, GetModel(thegame, 3), bi.i, bi.p));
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
	if(beaten != nullptr && beaten != item)
	{
		thegame->RemoveObj(beaten);
		PlayDestroyed();
	}
	item->i = mi.toI;
	item->p = mi.toP;
	item->x = hex->x;
	item->z = hex->z;
	hex->c = item->c;
}

static void Fire(Game* thegame, const FireItem& fi)
{
	base* turret = getItem(thegame, fi.fromI, fi.fromP);
	base* target = getItem(thegame, fi.toI, fi.toP);
	if(turret && target && turret != target)
		AddFlare(thegame, turret, target);
}

static void Sell(Game* thegame, const SellItem& si)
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
			thegame->messages.AddMessage(link.AsString());
		break;
	case ctNOTICE:
		thegame->messages.SetNotice(link.AsString());
		break;
	case ctMENU:
		//there can be an old board or menu if we've reconnected
		thegame->CleanObjs();
		thegame->setup = false;
		thegame->playerColor = white;
		thegame->menu = true;
		break;
	case ctCOLORGRANTED:
		Handle<ColorChoice>(thegame, link, ColorGranted);
		break;
	case ctSTATUS:
		Handle<GameStatus>(thegame, link, Status);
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
	case ctSELL:
		Handle<SellItem>(thegame, link, Sell);
		break;
	case ctWAIT:
		Handle<PieceWait>(thegame, link, Wait);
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
