#include "flare.h"
#include "game.h"
#include "model.h"
#include "renderer.h"
#include "audio.h"
#include <algorithm>
#include <cmath>
using namespace std;

namespace client
{

base* getHexagon(Game* thegame, int i, int p);

namespace
{
	const float FLIGHT_SECONDS = 1.5f;			//however near the target is
	const float SECONDS_PER_UNIT = 0.15f;		//and this much more for the way there: 3.5 seconds at the longest range
	const float FADE_SECONDS = 1.8f;
	const float HEIGHT = 0.5f;					//of the arc, as a part of its length
	const float DIMMED = 0.5f;					//how bright the board is while a flare burns, so the flare stands out

	const glm::vec3 HOT(1.0f, 0.97f, 0.88f);
	const glm::vec3 WARM(1.0f, 0.42f, 0.08f);

	// Where it is, `age` seconds after it was fired.
	glm::vec3 Position(const Flare& f, float age)
	{
		const float t = clamp(age / f.flight, 0.0f, 1.0f);
		glm::vec3 at = glm::mix(f.from, f.to, t);
		at.y += 4.0f * t * (1.0f - t) * HEIGHT * glm::distance(f.from, f.to);
		return at;
	}

	// An uneven flicker, from about 0.6 to 1. The waves don't line up, so it doesn't seem to repeat.
	float Flicker(float age)
	{
		return 0.8f + 0.09f * sin(age * 23.0f) + 0.07f * sin(age * 37.7f + 1.0f) + 0.05f * sin(age * 61.3f + 2.0f);
	}

	// How strongly it burns: it lights up quickly, and dies down once it has landed.
	float Strength(const Flare& f)
	{
		if(f.age < f.flight)
			return min(f.age / 0.25f, 1.0f);
		const float left = max(1.0f - (f.age - f.flight) / FADE_SECONDS, 0.0f);
		return left * left;
	}
}

void AddFlare(Game* thegame, const base* turret, base* target)
{
	Flare f;
	f.from = glm::vec3(turret->x, 1.2f, turret->z);
	f.to = glm::vec3(target->x, 0.6f, target->z);
	f.age = 0.0f;
	f.flight = FLIGHT_SECONDS + SECONDS_PER_UNIT * glm::distance(f.from, f.to);
	f.target = target;
	f.shooter = turret->c;
	thegame->TakeObj(target);
	thegame->flares.push_back(f);
}

void RunFlares(Game* thegame, float seconds)
{
	static const char* colors[] = { "White", "Red", "Green", "Blue", "Yellow", "Orange", "Cyan" };
	for(auto index = thegame->flares.begin(); index != thegame->flares.end(); )
	{
		Flare& f = *index;
		f.age += seconds;
		if(f.target != nullptr)
		{
			f.target->onStep(seconds);
			if(base* under = getHexagon(thegame, f.target->i, f.target->p))
				f.target->y = under->y;
			if(f.age >= f.flight)
			{
				const int kind = f.target->m->modelNum;
				const char* name = (kind == 2 ? "base" : kind == 3 ? "turret" : "walker");
				thegame->messages.AddMessage(string(colors[f.shooter]) + "'s turret has destroyed " + colors[f.target->c] + "'s " + name + ".");
				PlayDestroyed();
				delete f.target;
				f.target = nullptr;
			}
		}
		if(f.age >= f.flight + FADE_SECONDS)
			index = thegame->flares.erase(index);
		else
			++index;
	}
}

void LightFlares(Game* thegame)
{
	vector<glm::vec4> lights;
	float strongest = 0.0f;
	for(const Flare& f : thegame->flares)
	{
		const float strength = Strength(f);
		//a little above where it is, or it would only graze the tiles once it has landed
		lights.push_back(glm::vec4(Position(f, f.age) + glm::vec3(0.0f, 1.0f, 0.0f), strength * Flicker(f.age)));
		strongest = max(strongest, strength);
	}
	LightBoard(glm::mix(1.0f, DIMMED, strongest), lights);
}

void DrawFlares(Game* thegame)
{
	for(const Flare& f : thegame->flares)
	{
		if(f.target != nullptr)
			DrawPiece(f.target->m, f.target->x, f.target->y, f.target->z, f.target->scale, f.target->rotation, f.target->c);
	}
	for(const Flare& f : thegame->flares)
	{
		const float strength = Strength(f);
		//the trail, thinning out behind it, which catches up once it has landed
		const int puffs = 14;
		for(int n = puffs; n > 0; --n)
		{
			const float then = f.age - n * 0.035f;
			if(then < 0.0f || then >= f.flight)
				continue;
			const float left = 1.0f - static_cast<float>(n) / (puffs + 1);
			DrawGlow(Position(f, then), 0.75f * left, WARM, 0.55f * left * Flicker(then));
		}
		const float flicker = Flicker(f.age);
		//it flares up as it hits
		const float since = f.age - f.flight;
		const float burst = (since >= 0.0f ? 1.0f + 0.8f * max(1.0f - since / 0.35f, 0.0f) : 1.0f);
		const glm::vec3 at = Position(f, f.age);
		DrawGlow(at, 3.4f * burst * (0.7f + 0.3f * flicker), WARM, 0.75f * strength * flicker);
		DrawGlow(at, 1.15f * burst * flicker, HOT, strength);
	}
}
}
