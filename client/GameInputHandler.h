#pragma once
#include "InputHandler.h"

namespace client
{
class GameInputHandler : public InputHandler
{
public:
	GameInputHandler(Game* g, NetworkClient* c);
	virtual ~GameInputHandler();

	virtual void handleMouseClick(InputEvent e);
	virtual void handleButtonPress(InputEvent e);
};

}
