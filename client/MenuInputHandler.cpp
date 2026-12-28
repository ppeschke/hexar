#include "MenuInputHandler.h"
#include "game.h"
#include "NetworkClient.h"
using namespace std;

namespace client
{

bool getHovered(Game* thegame, int& i, int& p);

MenuInputHandler::MenuInputHandler(Game* g, NetworkClient* c) : InputHandler(g, c)
{
}

MenuInputHandler::~MenuInputHandler()
{
}

void MenuInputHandler::handleMouseClick(InputEvent e)
{
	int i, p;
	if (getHovered(thegame, i, p))
	{
		//the tiles are the colors in order, without white
		ColorChoice cc = { static_cast<uint8_t>(p + 1) };
		Client->SendComreg(ctCHOOSECOLOR, &cc, sizeof(cc));
	}
}

void MenuInputHandler::handleButtonPress(InputEvent e)
{
	switch (e.getPressed())
	{
	case (char)27:	//escape
		if(thegame->typing)
			thegame->typing = false;
		else
			thegame->over = true;
		break;
	case (char)9:	//tab
		thegame->typing = !thegame->typing;
		break;
	case (char)8:	//backspace
		if(thegame->typing && thegame->chatString.size() > 0)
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
}
