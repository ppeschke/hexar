#pragma once
#include <string>
#include <list>
#include <vector>

#include "base.h"
#include "Camera.h"
#include "flare.h"
#include "MessageQueue.h"
#include "MenuInputHandler.h"
#include "GameInputHandler.h"
#include "NetworkMessage.h"

namespace client
{

// Part of the window that does the same as a key when it's clicked.
struct Button
{
	char key;
	float left, top, right, bottom;

	bool Has(float x, float y) const { return x >= left && x < right && y >= top && y < bottom; }
};

class Game
{
public:
	Game(NetworkClient* c);
	~Game(void);

	void CleanObjs();
	void RemoveObj(base* obj);
	// Takes it out of the list without deleting it.
	void TakeObj(base* obj);

	std::list<base*> objects;
	std::list<Flare> flares;
	std::list<MODEL*> models;
	bool over;
	bool setup;		// the game is on, so far as this client knows
	bool menu;		// picking colors
	bool typing;
	bool seated;	// connected, with a seat
	bool hadSeat;
	bool noAnswer;	// it's taking a while to connect
	bool asking;	// for the server's address
	std::string address;	// of the server; what's been typed so far while asking
	std::string addressProblem;	// what's wrong with what was typed, if anything
	std::string ended;		// why there's no point going on; empty while there is
	int seat;		// ours, from 0; -1 before we have one
	GameStatus status;
	int playerNum;
	int rings;		// how many tiles long each side of the board is
	color playerColor;
	float mouseX, mouseY;	// the pointer, in pixels from the top left; -1 when it's outside the window
	base* hover;	// the raised tile under the pointer
	base* sel1;		// the walker or turret that has been picked to move or fire
	char command;	// what a click on a tile does: B, W, T, M, F or S, or a space to buy the tile
	std::vector<Button> buttons;	// where they were last drawn
	MessageQueue messages;
	int credits;
	Camera camera;
	std::string chatString;
	MenuInputHandler mih;
	GameInputHandler gih;
};
}
