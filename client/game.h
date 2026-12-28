#pragma once
#include <string>
#include <list>

#include "base.h"
#include "Camera.h"
#include "MessageQueue.h"
#include "MenuInputHandler.h"
#include "GameInputHandler.h"

namespace client
{

class Game
{
public:
	Game(NetworkClient* c);
	~Game(void);

	void CleanObjs();
	void RemoveObj(base* obj);

	std::list<base*> objects;
	std::list<MODEL*> models;
	bool over;
	bool setup;
	bool typing;
	int playerNum;
	color playerColor;
	float mouseX, mouseY;	// the pointer, in pixels from the top left; -1 when it's outside the window
	base* hover;	// the raised tile under the pointer
	base* sel1;
	base* sel2;
	char command;
	MessageQueue messages;
	int credits;
	Camera camera;
	std::string chatString;
	MenuInputHandler mih;
	GameInputHandler gih;
};
}
