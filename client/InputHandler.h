#pragma once

#include "InputEvent.h"

namespace client
{

class Game;
class NetworkClient;

class InputHandler
{
public:
	InputHandler(Game* g, NetworkClient* client);
	virtual ~InputHandler();

	void handleMouseMove(InputEvent e);
	virtual void handleMouseClick(InputEvent e) = 0;
	virtual void handleButtonPress(InputEvent e) = 0;

protected:
	// Tab, and every key while chat is being typed. True if it was one of those.
	bool handleTyping(InputEvent e);

	Game* thegame;
	NetworkClient* Client;
};

}
