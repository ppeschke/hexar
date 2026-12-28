#pragma once
#include <glm/glm.hpp>
#include "color.h"

// The burning light a turret fires.
namespace client
{

class Game;
class base;

struct Flare
{
	glm::vec3 from, to;
	float age;		// seconds since it was fired
	float flight;	// seconds until it lands
	base* target;	// out of the game already, but shown until the flare lands. The flare owns it until then.
	color shooter;
};

// Fires at a piece, which is taken off the board.
void AddFlare(Game* thegame, const base* turret, base* target);
void RunFlares(Game* thegame, float seconds);
// Lights the board. Call it before drawing that, and DrawFlares after.
void LightFlares(Game* thegame);
void DrawFlares(Game* thegame);
}
