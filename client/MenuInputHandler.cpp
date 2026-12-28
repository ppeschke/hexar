#include "MenuInputHandler.h"
#include "game.h"
#include "NetworkClient.h"
using namespace std;

namespace client
{

MenuInputHandler::MenuInputHandler(Game* g, NetworkClient* c) : InputHandler(g, c)
{
}

MenuInputHandler::~MenuInputHandler()
{
}

void MenuInputHandler::handleMouseClick(InputEvent e)
{
	//there's nothing here but buttons, which count as their keys
}

void MenuInputHandler::handleButtonPress(InputEvent e)
{
	const char key = e.getPressed();
	if(handleTyping(e))
		return;
	if(key == 27)	//escape
		thegame->over = true;
	else if(thegame->menu && key >= '1' && key <= '6')
	{
		//the colors in order, without white
		ColorChoice cc = { static_cast<uint8_t>(key - '0') };
		Client->SendComreg(ctCHOOSECOLOR, &cc, sizeof(cc));
	}
}
}
