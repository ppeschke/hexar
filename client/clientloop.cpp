#include "clientloop.h"
#include "game.h"
#include "common.h"
#include "NetworkClient.h"
#include "renderer.h"
#include "audio.h"
#include "ui.h"
#include "window.h"
#include <chrono>
using namespace std;

namespace client
{

void doAction(Game* thegame, const LinkEntry& link);
void UpdateHover(Game* thegame);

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
		else if(e.getPressed() == '^' || e.getPressed() == 'v')
		{
			//the wheel only does something over the speaker, with a tick to hear the volume by
			if(ButtonUnderPointer(thegame) == SOUND_BUTTON)
			{
				ChangeVolume(e.getPressed() == '^' ? 5 : -5);
				PlayHover();
			}
		}
		else if(ButtonUnderPointer(thegame) == SOUND_BUTTON)
			ToggleMute();
		else if(char key = ButtonUnderPointer(thegame))
		{
			//the same as its key, but it's never part of what's being typed
			if(key != 9)
				thegame->typing = false;
			h->handleButtonPress(InputEvent(keyboard, key, 0.0f, 0.0f));
		}
		else
			h->handleMouseClick(e);
	}
}

static void Render(Game* thegame)
{
	StartRender();
	LightFlares(thegame);
	//the tiles come first in the list
	for(base* obj : thegame->objects)
	{
		if(obj->m->modelNum == 1)
			DrawModel(obj->m, obj->x, obj->y, obj->z, obj->scale, obj->rotation, obj->c);
		else
			DrawPiece(obj->m, obj->x, obj->y, obj->z, obj->scale, obj->rotation, obj->c);
	}
	DrawFlares(thegame);
	DrawUI(thegame);
	EndRender();
}

static bool Play(uint32_t address, string& problem)
{
	NetworkClient Client(address);
	Game thegame(&Client);
	if(!LoadGraphics(&thegame, problem))
		return false;

	thegame.asking = (address == 0);
	if(address != 0)
		thegame.address = IPtoString(address);
	float connecting = 0.0f;
	LinkEntry message;
	updateTime();
	while(!thegame.over && PollWindow() && !WaitForQuit(0))
	{
		float seconds = updateTime();
		HandleInputs(InputEvents(), &thegame);
		while(Client.NextMessage(message))
			doAction(&thegame, message);

		const bool seated = Client.Seated();
		thegame.asking = thegame.asking && !seated && !Client.Ended();
		if(seated != thegame.seated || thegame.asking)
			connecting = 0.0f;
		connecting += seconds;
		thegame.seated = seated;
		thegame.hadSeat = thegame.hadSeat || seated;
		thegame.noAnswer = (!seated && connecting >= STILL_TRYING_SECONDS);
		thegame.seat = Client.Seat();
		if(Client.Ended())
			thegame.ended = Client.WhyEnded();

		thegame.messages.Run(seconds);
		for(base* obj : thegame.objects)
			obj->onStep(seconds);
		RunFlares(&thegame, seconds);
		if(!thegame.objects.empty())
			thegame.camera.Run();
		UpdateHover(&thegame);
		RunAudio(seconds);
		Render(&thegame);
	}
	return true;
}

bool RunClient(uint32_t address, string& problem)
{
	if(!OpenGameWindow(problem))
		return false;
	OpenAudio();
	bool ok = InitGraphics(problem) && Play(address, problem);
	CloseAudio();
	CloseGraphics();
	CloseGameWindow();
	return ok;
}
}
