#include "InputHandler.h"
#include "game.h"
#include "NetworkClient.h"
using namespace std;

namespace client
{

InputHandler::InputHandler(Game* g, NetworkClient* client)
{
	this->thegame = g;
	Client = client;
}

InputHandler::~InputHandler()
{
}

void InputHandler::handleMouseMove(InputEvent e)
{
	thegame->mouseX = e.getX();
	thegame->mouseY = e.getZ();
}

bool InputHandler::handleTyping(InputEvent e)
{
	const char key = e.getPressed();
	string& words = thegame->chatString;
	if(key == 9)	//tab
	{
		thegame->typing = !thegame->typing;
		return true;
	}
	if(!thegame->typing)
		return false;
	switch(key)
	{
	case (char)27:	//escape
		thegame->typing = false;
		break;
	case (char)8:	//backspace
		if(!words.empty())
			words.pop_back();
		break;
	case (char)13:	//enter
		Client->SendChat(words);
		words.clear();
		thegame->typing = false;
		break;
	default:
		if(key >= 32 && words.size() < MAX_TEXT_LENGTH)
			words += key;
		break;
	}
	return true;
}
}
