#include "ui.h"
#include "game.h"
#include "model.h"
#include "renderer.h"
#include "window.h"
#include "audio.h"
#include "server/global.h"
#include <algorithm>
#include <cmath>
using namespace std;

namespace client
{

string toString(int i);
int Income(Game* thegame, color c);
int CountPieces(Game* thegame, color c, int modelNum, bool ready);
string WhyNot(Game* thegame, char tool);
bool MayMove(Game* thegame, base* walker, base* tile);
bool MayFire(Game* thegame, base* turret, base* target);
int SalePrice(Game* thegame, const base* item);
int CountSellable(Game* thegame);
base* getItem(Game* thegame, int i, int p);

namespace
{
	const Paint WHITE(1.0f, 1.0f, 1.0f, 1.0f);
	const Paint BRIGHT(0.91f, 0.93f, 0.95f, 1.0f);
	const Paint PLAIN(0.77f, 0.81f, 0.85f, 1.0f);
	const Paint DIM(0.65f, 0.70f, 0.75f, 1.0f);
	const Paint OFF(0.54f, 0.58f, 0.64f, 1.0f);		//things that can't be used now
	const Paint OFF_LINE(0.29f, 0.33f, 0.38f, 1.0f);
	const Paint ALERT(1.0f, 0.82f, 0.25f, 1.0f);
	const Paint BLACK(0.0f, 0.0f, 0.0f, 1.0f);
	const Paint BOX(0.07f, 0.09f, 0.12f, 1.0f);

	const float MIDDLE = WINDOW_WIDTH / 2.0f;
	const float EDGE = 28.0f;	//from the sides of the window
	const float LOG_LEFT = 1026.0f;
	const float LOG_WIDTH = WINDOW_WIDTH - EDGE - LOG_LEFT;
	const float LINE = 20.0f;	//from one line of messages to the next
	const size_t LOG_LINES = 7;

	const char TAB = 9, ENTER = 13, ESCAPE = 27;

	const char* ColorName(int c)
	{
		static const char* names[] = { "White", "Red", "Green", "Blue", "Yellow", "Orange", "Cyan" };
		return names[c >= white && c <= cyan ? c : white];
	}

	// A player's color, light enough to read on black.
	Paint TextColor(int c)
	{
		static const Paint paints[] = {
			BRIGHT, { 1.0f, 0.35f, 0.31f, 1.0f }, { 0.21f, 0.85f, 0.29f, 1.0f }, { 0.43f, 0.55f, 1.0f, 1.0f },
			{ 1.0f, 0.92f, 0.23f, 1.0f }, { 1.0f, 0.60f, 0.20f, 1.0f }, { 0.30f, 0.90f, 0.95f, 1.0f },
		};
		return paints[c >= white && c <= cyan ? c : white];
	}

	// The same, dark enough to put white text on.
	Paint ButtonColor(int c, bool lit)
	{
		static const Paint paints[] = {
			{ 0.30f, 0.33f, 0.38f, 1.0f }, { 0.70f, 0.15f, 0.12f, 1.0f }, { 0.09f, 0.46f, 0.15f, 1.0f }, { 0.18f, 0.26f, 0.78f, 1.0f },
			{ 0.50f, 0.42f, 0.0f, 1.0f }, { 0.65f, 0.32f, 0.0f, 1.0f }, { 0.04f, 0.45f, 0.49f, 1.0f },
		};
		Paint paint = paints[c >= white && c <= cyan ? c : white];
		return lit ? glm::mix(paint, WHITE, 0.15f) : paint;
	}

	string PlayerName(const Game* thegame, int seat)
	{
		int c = thegame->status.seats[seat].color;
		return c != white ? ColorName(c) : "Player " + toString(seat + 1);
	}

	// Pointing up, like the tiles.
	Shape Hex(float x, float y, float halfWidth, float halfHeight)
	{
		return { { x, y - halfHeight }, { x + halfWidth, y - halfHeight / 2 }, { x + halfWidth, y + halfHeight / 2 },
			{ x, y + halfHeight }, { x - halfWidth, y + halfHeight / 2 }, { x - halfWidth, y - halfHeight / 2 } };
	}

	// Makes part of the window a button. Returns whether the pointer is on it.
	bool AddButton(Game* thegame, char key, float left, float top, float right, float bottom)
	{
		Button b = { key, left, top, right, bottom };
		thegame->buttons.push_back(b);
		return b.Has(thegame->mouseX, thegame->mouseY);
	}

	// A word with the key that does the same after it, from its left edge or up to its right edge, or around its middle.
	void TextButton(Game* thegame, char key, const string& name, const string& keyName, float x, float baseline, Align align)
	{
		float nameWidth = WordsWidth(tsNOTE, name + " ");
		float width = nameWidth + WordsWidth(tsNOTE, keyName);
		float left = (alignRIGHT == align ? x - width : alignCENTER == align ? x - width / 2 : x);
		bool lit = AddButton(thegame, key, left - 10, baseline - 26, left + width + 10, baseline + 16);
		DrawWords(tsNOTE, name, left, baseline, lit ? WHITE : PLAIN);
		DrawWords(tsNOTE, keyName, left + nameWidth, baseline, lit ? PLAIN : DIM);
	}

	void DrawLine(glm::vec2 from, glm::vec2 to, float width, const Paint& paint)
	{
		const glm::vec2 along = glm::normalize(to - from) * width / 2.0f;
		const glm::vec2 side(along.y, -along.x);
		FillShape({ from + side, to + side, to - side, from - side }, paint);
	}

	// A speaker with up to two waves for the volume, or a cross when there's no sound. The wheel over it changes the
	// volume, and a click mutes it.
	void DrawSpeaker(Game* thegame)
	{
		const float x = 1008.0f, y = 660.0f;	//its middle
		const bool lit = AddButton(thegame, SOUND_BUTTON, x - 26, y - 24, x + 26, y + 24);
		const bool silent = Muted() || Volume() == 0;
		const Paint paint = (lit ? WHITE : silent ? DIM : PLAIN);
		FillShape({ { x - 14, y - 4 }, { x - 8, y - 4 }, { x - 8, y + 4 }, { x - 14, y + 4 } }, paint);
		FillShape({ { x - 9, y - 4 }, { x - 2, y - 10 }, { x - 2, y + 10 }, { x - 9, y + 4 } }, paint);
		if(silent)
		{
			DrawLine({ x + 4, y - 5 }, { x + 14, y + 5 }, 2.0f, paint);
			DrawLine({ x + 4, y + 5 }, { x + 14, y - 5 }, 2.0f, paint);
		}
		for(int wave = 1; !silent && wave <= (Volume() > 50 ? 2 : 1); ++wave)
		{
			const int steps = 10;
			glm::vec2 last;
			for(int i = 0; i <= steps; ++i)
			{
				const float angle = glm::radians(-45.0f + 90.0f * i / steps);
				const glm::vec2 at(x - 2 + 7 * wave * cos(angle), y + 7 * wave * sin(angle));
				if(i > 0)
					DrawLine(last, at, 2.0f, paint);
				last = at;
			}
		}
		if(!lit)
			return;
		const string state = (Muted() ? "Sound off" : "Volume " + toString(Volume()) + "%");
		const string help = (Muted() ? "Click to turn it on" : "Click to mute, scroll to change");
		const float half = WordsWidth(tsSMALL, help) / 2 + 12, top = y - 78;
		const Shape box = { { x - half, top }, { x + half, top }, { x + half, top + 50 }, { x - half, top + 50 } };
		FillShape(box, BOX);
		OutlineShape(box, 1.0f, OFF_LINE);
		DrawWords(tsNOTE, state, x, top + 21, BRIGHT, alignCENTER);
		DrawWords(tsSMALL, help, x, top + 40, DIM, alignCENTER);
	}

	// The top of a tile, a little larger than it is, so an outline goes around it.
	Shape TileShape(const base* tile)
	{
		static const float corners[6][2] = { { 0.0f, 1.2f }, { 1.19f, 0.7f }, { 1.19f, -0.6f }, { 0.0f, -1.1f }, { -1.19f, -0.6f }, { -1.19f, 0.7f } };
		Shape shape;
		for(const float* corner : corners)
		{
			glm::vec2 at;
			if(BoardToPixel(tile->x + corner[0], tile->y, tile->z + corner[1], at))
				shape.push_back(at);
		}
		return shape;
	}

	// The pieces that could be picked, or the one that has been, and where it can go or what it can hit.
	void DrawChoices(Game* thegame)
	{
		const char command = thegame->command;
		if(command != 'M' && command != 'F' && command != 'S')
			return;
		const int modelNum = (command == 'M' ? 4 : 3);
		const Paint enemy = (thegame->playerColor == yellow ? TextColor(red) : ALERT);
		list<base*> picked;
		for(base* tile : thegame->objects)
		{
			if(tile->m->modelNum != 1)
				continue;
			base* item = getItem(thegame, tile->i, tile->p);
			if(command == 'S')
			{
				if(SalePrice(thegame, item) > 0)
					picked.push_back(tile);
			}
			else if(thegame->sel1 == nullptr)
			{
				if(item && item->c == thegame->playerColor && item->m->modelNum == modelNum && item->wait == 0)
					picked.push_back(tile);
			}
			else if(item == thegame->sel1)
				picked.push_back(tile);
			else if(command == 'M' ? MayMove(thegame, thegame->sel1, tile) : item && MayFire(thegame, thegame->sel1, item))
			{
				OutlineShape(TileShape(tile), 3.0f, item ? enemy : TextColor(thegame->playerColor));
				glm::vec2 at;
				if(item == nullptr && BoardToPixel(tile->x, tile->y, tile->z, at))
					FillShape(Hex(at.x, at.y, 5, 5), TextColor(thegame->playerColor));
			}
		}
		//last, so its neighbors' outlines don't cover it
		for(base* tile : picked)
			OutlineShape(TileShape(tile), 3.0f, WHITE);
	}

	string Hint(Game* thegame)
	{
		if(thegame->sel1 != nullptr)
		{
			bool any = false;
			for(base* obj : thegame->objects)
				any = any || (thegame->command == 'M' ? obj->m->modelNum == 1 && MayMove(thegame, thegame->sel1, obj) : MayFire(thegame, thegame->sel1, obj));
			if(thegame->command == 'M')
				return any ? "Pick a tile next to the walker. It takes the land for free." : "That walker has nowhere to go.";
			return any ? "Pick an outlined piece to destroy." : "That turret has no enemy in range.";
		}
		if(thegame->command == 'S')
		{
			//what they'd get for the one they're pointing at
			base* item = (thegame->hover ? getItem(thegame, thegame->hover->i, thegame->hover->p) : nullptr);
			if(const int price = SalePrice(thegame, item))
				return string("Click to sell this ") + (item->m->modelNum == 2 ? "base" : item->m->modelNum == 3 ? "turret" : "walker") + " for " + toString(price) + " credits.";
			return "Pick one of your pieces to sell it for half its price.";
		}
		switch(thegame->command)
		{
		case 'B':	return "Pick one of your empty tiles for the base.";
		case 'W':	return "Pick one of your empty tiles for the walker.";
		case 'T':	return "Pick one of your empty tiles for the turret.";
		case 'M':	return "Pick the walker to move.";
		case 'F':	return "Pick the turret to fire.";
		}
		return "Click land next to yours to buy it for " + toString(PLOTPRICE) + " credits, or pick an action below.";
	}

	void DrawHeadline(Game* thegame)
	{
		const GameStatus& status = thegame->status;
		string title, hint;
		Paint paint = BRIGHT, hintPaint = PLAIN;
		if(!thegame->ended.empty())
		{
			title = "You're not in the game";
			hint = thegame->ended + " Press Escape to leave.";
		}
		else if(thegame->asking)
		{
			title = "Join a game";
			hint = "What's the server's IP address? Ask whoever is hosting.";
			if(!thegame->addressProblem.empty())
			{
				hint = thegame->addressProblem;
				hintPaint = ALERT;
			}
		}
		else if(!thegame->seated)
		{
			title = (thegame->hadSeat ? "Connection lost" : "Connecting");
			hint = (thegame->hadSeat ? "Trying to get your seat back." : "Looking for a game at " + thegame->address + ".");
			if(thegame->noAnswer)
				hint += " No answer yet, still trying.";
			paint = ALERT;
		}
		else if(thegame->menu)
		{
			int picking = 0;
			for(int i = 0; i < status.playerCount; ++i)
				picking += (status.seats[i].color == white);
			if(thegame->playerColor == white)
			{
				title = "Pick your color";
				hint = (status.playerCount == 1 ? "The game starts once you have one." : "The game starts once everyone has one.");
			}
			else
			{
				title = string("You're ") + ColorName(thegame->playerColor);
				hint = (picking == 1 ? "One more player has to pick. " : toString(picking) + " more players have to pick. ") + "You can still change yours.";
				paint = TextColor(thegame->playerColor);
			}
		}
		else if(thegame->objects.empty())
		{
			int here = 0;
			for(int i = 0; i < status.playerCount; ++i)
				here += status.seats[i].connected;
			title = "Waiting for players";
			hint = toString(here) + " of " + toString(status.playerCount) + " are here.";
		}
		else if(status.over)
		{
			title = "The game is over";
			for(int i = 0; i < status.playerCount; ++i)
			{
				if(!status.seats[i].active)
					continue;
				title = (i == thegame->seat ? "You win" : PlayerName(thegame, i) + " wins");
				paint = TextColor(status.seats[i].color);
			}
			hint = "The game is over. Press Escape to leave.";
		}
		else if(status.turn < status.playerCount)
		{
			const SeatStatus& current = status.seats[status.turn];
			paint = TextColor(current.color);
			if(status.turn == thegame->seat)
			{
				title = "Your turn";
				hint = Hint(thegame);
			}
			else if(!current.connected)
			{
				title = "Waiting for " + PlayerName(thegame, status.turn);
				hint = "They've lost their connection. Their seat is kept.";
			}
			else
				title = PlayerName(thegame, status.turn) + "'s turn";
			if(status.turn != thegame->seat && thegame->seat >= 0 && !status.seats[thegame->seat].active)
				hint = "You've lost all your land, so you're out. You can keep watching.";
		}
		const string& notice = thegame->messages.Notice();
		const bool large = thegame->objects.empty();
		DrawWords(large ? tsTITLE : tsHEADLINE, title, MIDDLE, large ? 229.0f : 54.0f, paint, alignCENTER);
		DrawWords(tsTEXT, notice.empty() ? hint : notice, MIDDLE, large ? 264.0f : 82.0f, notice.empty() ? hintPaint : ALERT, alignCENTER);
	}

	void DrawPlayers(Game* thegame)
	{
		const GameStatus& status = thegame->status;
		const bool playing = !thegame->objects.empty();
		for(int i = 0; i < status.playerCount; ++i)
		{
			const SeatStatus& seat = status.seats[i];
			const float y = 41.0f + 40.0f * i;
			const bool current = (playing && status.turn == i);
			const Paint paint = TextColor(seat.color);
			const Shape hex = Hex(EDGE + 12, y, 11, 12);
			if(!seat.connected || (playing && !seat.active))
				OutlineShape(hex, 2.0f, seat.color == white ? OFF_LINE : paint, !seat.connected);
			else if(seat.color == white)
				OutlineShape(hex, 2.0f, DIM);
			else
			{
				FillShape(hex, paint);
				if(current)
					OutlineShape(hex, 2.0f, WHITE);
			}

			const string name = (playing ? PlayerName(thegame, i) : "Player " + toString(i + 1));
			const TextStyle style = (current ? tsNAMEBOLD : tsNAME);
			DrawWords(style, name, 64, y + 6, playing && !seat.active ? DIM : BRIGHT);
			if(i == thegame->seat)
				DrawWords(tsNAME, "you", 64 + WordsWidth(style, name + " "), y + 6, DIM);

			string state;
			if(playing && !seat.active)
				state = "Out";
			else if(!seat.connected)
				state = (playing || thegame->menu ? "Offline" : "Not here yet");
			else if(playing)
			{
				int tiles = CountPieces(thegame, (color)seat.color, 1, false);
				state = toString(tiles) + (tiles == 1 ? " tile" : " tiles");
			}
			else if(thegame->menu)
				state = (seat.color == white ? "Picking" : ColorName(seat.color));
			else
				state = "Here";
			DrawWords(tsNOTE, state, 238, y + 6, state == "Offline" ? ALERT : PLAIN, alignRIGHT);
		}
	}

	// The last few messages. Returns how far down they reach.
	float DrawLog(Game* thegame)
	{
		struct Entry { vector<string> lines; int c; bool chat; };
		list<Entry> shown;
		size_t lines = 0;
		const deque<string>& log = thegame->messages.Log();
		for(auto index = log.rbegin(); index != log.rend(); ++index)
		{
			Entry entry = { WrapWords(tsNOTE, *index, LOG_WIDTH), white, false };
			lines += entry.lines.size();
			if(lines > LOG_LINES && !shown.empty())
				break;
			for(int i = 0; i < thegame->status.playerCount; ++i)
			{
				const int c = thegame->status.seats[i].color;
				const string name = ColorName(c);
				if(c == white || index->compare(0, name.size(), name) != 0 || index->size() == name.size())
					continue;
				const char after = (*index)[name.size()];
				if(after == ' ' || after == ':' || after == '\'')
				{
					entry.c = c;
					entry.chat = (after == ':');
				}
			}
			shown.push_front(entry);
		}

		float baseline = 44.0f;
		for(const Entry& entry : shown)
		{
			for(size_t i = 0; i < entry.lines.size(); ++i)
			{
				float x = LOG_LEFT;
				string words = entry.lines[i];
				if(i == 0 && entry.c != white)
				{
					string name = string(ColorName(entry.c)) + (entry.chat ? ":" : "");
					DrawWords(tsNOTE, name, x, baseline, TextColor(entry.c));
					x += WordsWidth(tsNOTE, name);
					words = words.substr(min(name.size(), words.size()));
				}
				DrawWords(tsNOTE, words, x, baseline, entry.chat ? BRIGHT : PLAIN);
				baseline += LINE;
			}
			baseline += 8;
		}
		return baseline - LINE;
	}

	// Where chat is typed, or the button that opens it.
	void DrawChat(Game* thegame, float left, float top)
	{
		if(!thegame->typing)
		{
			TextButton(thegame, TAB, "Chat", "Tab", left, top + 26, alignLEFT);
			return;
		}
		vector<string> lines = WrapWords(tsNOTE, thegame->chatString, LOG_WIDTH - 24);
		if(lines.empty())
			lines.push_back("");
		//wrapping leaves out the space that's just been typed
		if(!thegame->chatString.empty() && thegame->chatString.back() == ' ')
			lines.back() += ' ';
		if(lines.size() > 3)
			lines.erase(lines.begin(), lines.end() - 3);
		const float bottom = top + 14 + LINE * lines.size();
		const Shape box = { { left, top }, { left + LOG_WIDTH, top }, { left + LOG_WIDTH, bottom }, { left, bottom } };
		FillShape(box, BOX);
		OutlineShape(box, 1.0f, DIM);
		float baseline = top + 22;
		for(const string& line : lines)
		{
			DrawWords(tsNOTE, line, left + 10, baseline, BRIGHT);
			baseline += LINE;
		}
		const float x = left + 11 + WordsWidth(tsNOTE, lines.back()), y = baseline - LINE;
		FillShape({ { x, y - 14 }, { x + 2, y - 14 }, { x + 2, y + 4 }, { x, y + 4 } }, WHITE);
		DrawWords(tsSMALL, "Enter sends it, Escape closes it", left, bottom + 20, DIM);
	}

	// Where the server's address is typed.
	void DrawAddress(Game* thegame)
	{
		const float left = MIDDLE - 140, right = MIDDLE + 140, top = 320, bottom = 368;
		const Shape box = { { left, top }, { right, top }, { right, bottom }, { left, bottom } };
		FillShape(box, BOX);
		OutlineShape(box, 1.0f, DIM);
		float x = left + 16;
		if(thegame->address.empty())
			DrawWords(tsNAME, "Like 192.168.1.20", x + 7, 351, OFF);
		else
		{
			DrawWords(tsNAME, thegame->address, x, 351, BRIGHT);
			x += WordsWidth(tsNAME, thegame->address) + 1;
		}
		FillShape({ { x, 333 }, { x + 2, 333 }, { x + 2, 355 }, { x, 355 } }, WHITE);
		if(!thegame->address.empty())
			TextButton(thegame, ENTER, "Connect", "Enter", MIDDLE, 410, alignCENTER);
	}

	void DrawColors(Game* thegame)
	{
		static const Paint fills[] = {
			{ 1.0f, 0.0f, 0.0f, 1.0f }, { 0.0f, 0.88f, 0.0f, 1.0f }, { 0.17f, 0.24f, 1.0f, 1.0f },
			{ 1.0f, 1.0f, 0.0f, 1.0f }, { 1.0f, 0.5f, 0.0f, 1.0f }, { 0.0f, 1.0f, 1.0f, 1.0f },
		};
		char pointed = 0;
		for(int n = 0; n < 6; ++n)
		{
			const float x = MIDDLE + (n - 2.5f) * 166.7f, y = 385.0f;
			int owner = -1;
			for(int i = 0; i < thegame->status.playerCount; ++i)
			{
				if(thegame->status.seats[i].color == n + 1)
					owner = i;
			}
			const bool taken = (owner >= 0 && owner != thegame->seat);
			if(taken)
				OutlineShape(Hex(x, y, 53, 59), 3.0f, fills[n], true);
			else if(owner >= 0)
			{
				FillShape(Hex(x, y, 53, 59), fills[n]);
				OutlineShape(Hex(x, y, 62, 69), 3.0f, WHITE);
			}
			else
			{
				const char key = static_cast<char>('1' + n);
				const bool lit = AddButton(thegame, key, x - 62, y - 69, x + 62, y + 105);
				if(lit)
					pointed = key;
				FillShape(lit ? Hex(x, y, 57, 63) : Hex(x, y, 53, 59), fills[n]);
			}
			DrawWords(tsNAME, ColorName(n + 1), x, 479, taken ? DIM : BRIGHT, alignCENTER);
			if(owner >= 0)
				DrawWords(tsNOTE, taken ? "Player " + toString(owner + 1) : "You", x, 507, DIM, alignCENTER);
		}
		static char last = 0;
		if(pointed != 0 && pointed != last)
			PlayHover();
		last = pointed;
	}

	void DrawCredits(Game* thegame)
	{
		const Paint paint = TextColor(thegame->playerColor);
		const string credits = toString(thegame->credits);
		const int income = Income(thegame, thegame->playerColor);
		DrawWords(tsSMALL, "Credits", EDGE, 646, DIM);
		DrawWords(tsCREDITS, credits, EDGE, 691, paint);
		DrawWords(tsNAME, (income < 0 ? "" : "+") + toString(income) + " a turn", EDGE + WordsWidth(tsCREDITS, credits) + 13, 691, BRIGHT);
	}

	// What's under a tool's name: its price, what it can be used with, or what's missing.
	string ToolNote(Game* thegame, char tool)
	{
		const bool mine = (thegame->status.turn == thegame->seat);
		const color c = thegame->playerColor;
		if(tool == 'M')
		{
			const int all = CountPieces(thegame, c, 4, false), ready = CountPieces(thegame, c, 4, true);
			if(all == 0)
				return "No walker";
			if(mine && ready == 0)
				return "Moved";
			const int count = (mine ? ready : all);
			return toString(count) + (count == 1 ? " walker" : " walkers");
		}
		if(tool == 'F')
		{
			if(CountPieces(thegame, c, 3, false) == 0)
				return "No turret";
			const int ready = CountPieces(thegame, c, 3, true);
			if(ready > 0)
				return toString(ready) + " ready";
			int wait = TURRETCOOLDOWN;
			for(base* obj : thegame->objects)
			{
				if(obj->c == c && obj->m->modelNum == 3)
					wait = min(wait, obj->wait);
			}
			return "In " + toString(wait) + (wait == 1 ? " turn" : " turns");
		}
		if(tool == 'S')
			return CountSellable(thegame) == 0 ? "Nothing" : "Half price";
		const int price = (tool == 'B' ? BASEPRICE : tool == 'W' ? WALKERPRICE : TURRETPRICE);
		return mine && thegame->credits < price ? toString(price - thegame->credits) + " short" : toString(price);
	}

	void DrawTools(Game* thegame)
	{
		static const struct { char key; const char* name; } tools[] = { { 'B', "Base" }, { 'W', "Walker" }, { 'T', "Turret" }, { 'M', "Move" }, { 'F', "Fire" }, { 'S', "Sell" } };
		float x = MIDDLE - 250;
		for(const auto& tool : tools)
		{
			const bool usable = WhyNot(thegame, tool.key).empty();
			const bool selected = (thegame->command == tool.key);
			const bool lit = AddButton(thegame, tool.key, x - 48, 628, x + 48, 712) && usable;
			const Shape hex = Hex(x, 650, 15, 17);
			if(selected)
				FillShape(hex, ButtonColor(thegame->playerColor, lit));
			else if(lit)
				FillShape(hex, OFF_LINE);
			OutlineShape(hex, 2.0f, selected ? TextColor(thegame->playerColor) : usable ? PLAIN : OFF_LINE);
			DrawWords(tsLABEL, string(1, tool.key), x, 656, usable ? WHITE : OFF, alignCENTER);
			DrawWords(tsLABEL, tool.name, x, 685, usable ? BRIGHT : OFF, alignCENTER);
			DrawWords(tsSMALL, ToolNote(thegame, tool.key), x, 704, usable ? PLAIN : OFF, alignCENTER);
			x += 100;
		}
	}

	// The button that ends the turn, or when the next one comes.
	void DrawTurn(Game* thegame)
	{
		const GameStatus& status = thegame->status;
		const float right = WINDOW_WIDTH - 30.0f, left = right - 172, top = 642, bottom = 694;
		if(status.turn == thegame->seat)
		{
			const bool lit = AddButton(thegame, ' ', left, top, right, bottom);
			FillShape({ { left, (top + bottom) / 2 }, { left + 16, top }, { right - 16, top }, { right, (top + bottom) / 2 }, { right - 16, bottom }, { left + 16, bottom } },
				ButtonColor(thegame->playerColor, lit));
			const float nameWidth = WordsWidth(tsNAMEBOLD, "End turn "), width = nameWidth + WordsWidth(tsNOTE, "Space");
			const float x = (left + right - width) / 2;
			DrawWords(tsNAMEBOLD, "End turn", x, 674, WHITE);
			DrawWords(tsNOTE, "Space", x + nameWidth, 674, WHITE);
			return;
		}
		//whoever plays just before us
		int before = thegame->seat;
		do
			before = (before + status.playerCount - 1) % status.playerCount;
		while(before != status.turn && !status.seats[before].active);
		DrawWords(tsTEXT, before == status.turn ? "You're next." : "You go after " + PlayerName(thegame, before) + ".", WINDOW_WIDTH - EDGE, 674, DIM, alignRIGHT);
	}
}

void DrawUI(Game* thegame)
{
	const GameStatus& status = thegame->status;
	thegame->buttons.clear();
	StartUI();
	const bool playing = thegame->setup && thegame->seat >= 0 && status.turn < status.playerCount && status.seats[thegame->seat].active;
	if(playing)
		DrawChoices(thegame);
	DrawHeadline(thegame);
	DrawPlayers(thegame);
	const float below = DrawLog(thegame);
	if(thegame->setup)
	{
		DrawCredits(thegame);
		if(playing)
		{
			DrawTools(thegame);
			DrawTurn(thegame);
		}
		DrawChat(thegame, LOG_LEFT, below + 6);
	}
	else
	{
		if(thegame->asking)
			DrawAddress(thegame);
		else if(MayChangeAddress(thegame))
			TextButton(thegame, 'A', "Change address", "A", MIDDLE, 330, alignCENTER);
		if(thegame->menu)
			DrawColors(thegame);
		if(thegame->seated)
			DrawChat(thegame, EDGE, thegame->typing ? 610.0f : 656.0f);
	}
	DrawSpeaker(thegame);
	if(!thegame->setup || status.over || !thegame->ended.empty())
		TextButton(thegame, ESCAPE, "Leave", "Esc", WINDOW_WIDTH - EDGE, 682, alignRIGHT);
}

bool MayChangeAddress(const Game* thegame)
{
	return !thegame->asking && !thegame->seated && !thegame->hadSeat && thegame->ended.empty();
}

char ButtonUnderPointer(const Game* thegame)
{
	for(const Button& b : thegame->buttons)
	{
		if(b.Has(thegame->mouseX, thegame->mouseY))
			return b.key;
	}
	return 0;
}
}
