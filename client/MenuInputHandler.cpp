#include "MenuInputHandler.h"
#include "game.h"
#include "NetworkClient.h"
#include "ui.h"
#include "window.h"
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
	if(thegame->asking)
	{
		handleAddress(key);
		return;
	}
	if(handleTyping(e))
		return;
	if(key == 27)	//escape
		thegame->over = true;
	else if((key == 'a' || key == 'A') && MayChangeAddress(thegame))
	{
		Client->SetAddress(0);
		thegame->asking = true;	//what it was is still there to correct
	}
	else if(thegame->menu && key >= '1' && key <= '6')
	{
		//the colors in order, without white
		ColorChoice cc = { static_cast<uint8_t>(key - '0') };
		Client->SendComreg(ctCHOOSECOLOR, &cc, sizeof(cc));
	}
}

void MenuInputHandler::handleAddress(char key)
{
	string& address = thegame->address;
	uint32_t ip = 0;
	if(key == 27)	//escape
		thegame->over = true;
	else if(key == 8)	//backspace
	{
		if(!address.empty())
			address.pop_back();
		thegame->addressProblem.clear();
	}
	else if(key == 13)	//enter
	{
		if(ParseIP(address, ip))
		{
			Client->SetAddress(ip);
			thegame->address = IPtoString(ip);
			thegame->asking = false;
		}
		else if(!address.empty())
			thegame->addressProblem = "An address is four numbers from 0 to 255, with dots between them.";
	}
	else if(key == 22)	//Ctrl+V replaces what's there
	{
		address.clear();
		for(char c : ClipboardText())
			typeAddress(c);
	}
	else
		typeAddress(key);
}

//anything but digits and dots, like spaces or a line break, is left out
void MenuInputHandler::typeAddress(char c)
{
	if(((c >= '0' && c <= '9') || c == '.') && thegame->address.size() < 15)	//255.255.255.255
		thegame->address += c;
	thegame->addressProblem.clear();
}
}
