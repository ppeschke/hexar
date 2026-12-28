#include "clientloop.h"
#include "game.h"
#include "common.h"
#include "NetworkClient.h"
#include "renderer.h"
#include "window.h"
#include <chrono>
using namespace std;

namespace client
{

void doAction(Game* thegame, const LinkEntry& link);
void UpdateHover(Game* thegame);
string toString(int i);
int Income(Game* thegame, color c);

const float FOREVER = 1.0e9f;
const float STILL_TRYING_SECONDS = 5.0f;

// Seconds since the last call.
static float updateTime()
{
	static chrono::steady_clock::time_point last = chrono::steady_clock::now();
	chrono::steady_clock::time_point now = chrono::steady_clock::now();
	float seconds = chrono::duration<float>(now - last).count();
	last = now;
	return seconds;
}

static bool LoadGraphics(Game* thegame, string& problem)
{
	const char* files[] = { "hex7.x", "base2.x", "turret2.x", "walker2.x" };	//model numbers 1 to 4
	for(int i = 0; i < 4; ++i)
	{
		MODEL* temp = new MODEL;
		thegame->models.push_back(temp);
		if(!LoadModel(temp, files[i], i + 1, problem))
			return false;
	}
	return true;
}

static void HandleInputs(list<InputEvent>& events, Game* thegame)
{
	while(!events.empty())
	{
		InputEvent e = events.front();
		events.pop_front();
		InputHandler* h = &thegame->mih;
		if(thegame->setup)
			h = &thegame->gih;
		if(e.getType() == keyboard)
			h->handleButtonPress(e);
		else if(e.getPressed() == '!')
			h->handleMouseMove(e);
		else
			h->handleMouseClick(e);
	}
}

static void Render(Game* thegame)
{
	StartRender();
	for(base* obj : thegame->objects)
		DrawModel(obj->m, obj->x, obj->y, obj->z, obj->scale, obj->rotation, obj->c);
	if(thegame->setup)
	{
		int income = Income(thegame, thegame->playerColor);
		drawCredits("Credits: " + toString(thegame->credits) + (income < 0 ? " (" : " (+") + toString(income) + ")", thegame->playerColor);
	}
	thegame->messages.Render();
	if(thegame->typing)
		drawChat(thegame->chatString);
	EndRender();
}

static bool Play(uint32_t address, string& problem)
{
	NetworkClient Client(address);
	Game thegame(&Client);
	if(!LoadGraphics(&thegame, problem))
		return false;

	thegame.messages.AddMessage("connecting to " + IPtoString(address), STILL_TRYING_SECONDS);
	float connecting = 0.0f;
	bool seated = false, ended = false;
	LinkEntry message;
	updateTime();
	while(!thegame.over && PollWindow() && !WaitForQuit(0))
	{
		float seconds = updateTime();
		HandleInputs(InputEvents(), &thegame);
		while(Client.NextMessage(message))
			doAction(&thegame, message);

		if(!seated && Client.Seated())
		{
			seated = true;
			if(thegame.objects.empty())	//the menu hasn't started yet
				thegame.messages.AddMessage("connected, waiting for other players", 5.0f);
		}
		else if(seated && !Client.Seated())
		{
			seated = false;
			connecting = 0.0f;
			thegame.messages.AddMessage("The connection to the server was lost. Trying to get back in.", STILL_TRYING_SECONDS);
		}
		if(!ended && Client.Ended())
		{
			ended = true;
			thegame.messages.AddMessage(Client.WhyEnded() + " Press Escape to leave.", FOREVER);
		}
		connecting += seconds;
		if(!seated && !ended && connecting >= STILL_TRYING_SECONDS)
		{
			connecting = 0.0f;
			thegame.messages.AddMessage("no answer yet, still trying", STILL_TRYING_SECONDS);
		}

		thegame.messages.Run(seconds);
		for(base* obj : thegame.objects)
			obj->onStep(seconds);
		if(!thegame.objects.empty())
			thegame.camera.Run();
		UpdateHover(&thegame);
		Render(&thegame);
	}
	return true;
}

bool RunClient(uint32_t address, string& problem)
{
	if(!OpenGameWindow(problem))
		return false;
	bool ok = InitGraphics(problem) && Play(address, problem);
	CloseGraphics();
	CloseGameWindow();
	return ok;
}
}
