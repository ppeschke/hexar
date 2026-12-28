#include "game.h"
#include "model.h"
using namespace std;

namespace client
{

Game::Game(NetworkClient* c) : mih(this, c), gih(this, c)
{
	over = false;
	setup = false;
	typing = false;
	playerNum = 0;
	sel1 = nullptr;
	sel2 = nullptr;
	command = ' ';
	credits = 0;
	playerColor = white;
	mouseX = mouseY = -1.0f;
	hover = nullptr;
}

Game::~Game(void)
{
	CleanObjs();
	for(list<MODEL*>::iterator index = models.begin(); index != models.end(); ++index)
	{
		FreeModel(*index);
		delete (*index);
	}
}

void Game::CleanObjs()
{
	for(list<base*>::iterator index = objects.begin(); index != objects.end(); ++index)
	{
		delete (*index);
	}
	objects.clear();
	//these pointed into the list
	hover = sel1 = sel2 = nullptr;
}

void Game::RemoveObj(base* obj)
{
	if(obj == nullptr)
		return;
	if(hover == obj)
		hover = nullptr;
	if(sel1 == obj)
		sel1 = nullptr;
	if(sel2 == obj)
		sel2 = nullptr;
	objects.remove(obj);
	delete obj;
}
}
