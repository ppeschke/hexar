#pragma once
#include "InputHandler.h"

namespace client
{
class MenuInputHandler : public InputHandler
{
public:
	MenuInputHandler(Game* g, NetworkClient* c);
	virtual ~MenuInputHandler();

	virtual void handleMouseClick(InputEvent e);
	virtual void handleButtonPress(InputEvent e);

private:
	// Every key while the server's address is being typed.
	void handleAddress(char key);
	void typeAddress(char c);
};

}
