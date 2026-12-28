#include "GameInputHandler.h"
#include "game.h"
#include "NetworkClient.h"
using namespace std;

namespace client
{

bool getHovered(Game* thegame, int& i, int& p);
base* getHexagon(Game* thegame, int i, int p);
base* getItem(Game* thegame, int i, int p);

static void SendBuy(NetworkClient* Client, ItemType item, const base* tile)
{
	BuyItem bi = { item, static_cast<uint8_t>(tile->i), static_cast<uint8_t>(tile->p) };
	Client->SendComreg(ctBUY, &bi, sizeof(bi));
}

// What the next click does. A tile already picked for another command doesn't count for this one.
static void SetCommand(Game* thegame, char command)
{
	thegame->command = command;
	thegame->sel1 = thegame->sel2 = nullptr;
}

GameInputHandler::GameInputHandler(Game* g, NetworkClient* c) : InputHandler(g, c)
{
}

GameInputHandler::~GameInputHandler()
{
}

void GameInputHandler::handleMouseClick(InputEvent e)
{
	int i = -1, p = -1;
	switch(thegame->command)
	{
	case 'B':
		if(thegame->sel1 == nullptr)
		{
			//may set i and p
			getHovered(thegame, i, p);
			if(i != -1 && p != -1)
			{
				thegame->sel1 = getHexagon(thegame, i, p);
				SendBuy(Client, itBASE, thegame->sel1);
				thegame->command = ' ';
			}
			thegame->sel1 = nullptr;
		}
		break;
	case 'M':	//move or fire: from one tile to another
	case 'F':
		if(thegame->sel1 == nullptr)
		{
			//may set i and p
			getHovered(thegame, i, p);
			if(i != -1 && p != -1)
			{
				thegame->sel1 = getHexagon(thegame, i, p);
				base* item = getItem(thegame, thegame->sel1->i, thegame->sel1->p);
				if(item == nullptr)
				{
					thegame->messages.AddMessage("You must select a tile with something on it!", 3);
					thegame->sel1 = nullptr;
				}
			}
			else
				thegame->messages.AddMessage("Please select a tile.", 3);
		}
		else if(thegame->sel2 == nullptr)
		{
			//may set i and p
			getHovered(thegame, i, p);
			if(i != -1 && p != -1)
			{
				thegame->sel2 = getHexagon(thegame, i, p);
				if(thegame->command == 'M')
				{
					MoveItem mi = { static_cast<uint8_t>(thegame->sel1->i), static_cast<uint8_t>(thegame->sel1->p),
						static_cast<uint8_t>(thegame->sel2->i), static_cast<uint8_t>(thegame->sel2->p) };
					Client->SendComreg(ctMOVE, &mi, sizeof(mi));
				}
				else
				{
					FireItem fi = { static_cast<uint8_t>(thegame->sel1->i), static_cast<uint8_t>(thegame->sel1->p),
						static_cast<uint8_t>(thegame->sel2->i), static_cast<uint8_t>(thegame->sel2->p) };
					Client->SendComreg(ctFIRE, &fi, sizeof(fi));
				}
				thegame->command = ' ';
				thegame->sel1 = nullptr;
				thegame->sel2 = nullptr;
			}
			else
				thegame->messages.AddMessage("Please select a tile.", 3);
		}
		break;
	case 'W':
		if(thegame->sel1 == nullptr)
		{
			//may set i and p
			getHovered(thegame, i, p);
			if(i != -1 && p != -1)
			{
				thegame->sel1 = getHexagon(thegame, i, p);
				SendBuy(Client, itWALKER, thegame->sel1);
				thegame->command = ' ';
			}
			thegame->sel1 = nullptr;
		}
		break;
	case 'T':
		if(thegame->sel1 == nullptr)
		{
			//may set i and p
			getHovered(thegame, i, p);
			if(i != -1 && p != -1)
			{
				thegame->sel1 = getHexagon(thegame, i, p);
				SendBuy(Client, itTURRET, thegame->sel1);
				thegame->command = ' ';
			}
			thegame->sel1 = nullptr;
		}
		break;
	default:
		//may set i and p
		getHovered(thegame, i, p);
		if(i != -1 && p != -1)
		{
			thegame->sel1 = getHexagon(thegame, i, p);
			GrabTile gt = { static_cast<uint8_t>(thegame->sel1->i), static_cast<uint8_t>(thegame->sel1->p), static_cast<uint8_t>(thegame->playerColor) };
			Client->SendComreg(ctGRAB, &gt, sizeof(gt));
			thegame->command = ' ';
		}
		thegame->sel1 = nullptr;
		break;
	}
}

void GameInputHandler::handleButtonPress(InputEvent e)
{
	if(thegame->typing)
	{
		switch(e.getPressed())
		{
		case (char)27:	//escape
				thegame->typing = false;
			break;
		case (char)9:	//tab
			thegame->typing = false;
			break;
		case (char)8:	//backspace
			if(thegame->chatString.size() > 0)
				thegame->chatString = thegame->chatString.substr(0, thegame->chatString.size() - 1);
			break;
		case (char)10:	//line feed
		case (char)13:	//carriage return
			Client->SendChat(thegame->chatString);
			thegame->chatString = "";
			thegame->typing = false;
			break;
		default:
			if(thegame->typing && thegame->chatString.size() < MAX_TEXT_LENGTH)
				thegame->chatString += e.getPressed();
			break;
		}
	}
	else
	{
		switch(e.getPressed())
		{
		case (char)27:	//escape
			thegame->over = true;
			break;
		case (char)9:	//tab
			thegame->typing = true;
			break;
		case 't':
		case 'T':
			SetCommand(thegame, 'T');
			break;
		case 'w':
		case 'W':
			SetCommand(thegame, 'W');
			break;
		case 'b':
		case 'B':
			SetCommand(thegame, 'B');
			break;
		case 'm':
		case 'M':
			SetCommand(thegame, 'M');
			break;
		case 'f':
		case 'F':
			SetCommand(thegame, 'F');
			break;
		case 'g':
		case 'G':
			SetCommand(thegame, 'G');
			break;
		case ' ':
			Client->SendComreg(ctENDTURN);
			thegame->command = ' ';
			break;
		default:
			break;
		}
	}
}
}
