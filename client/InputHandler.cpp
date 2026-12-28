#include "InputHandler.h"
#include "game.h"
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
}
