#pragma once
#include <list>
#include <string>
#include "InputEvent.h"

// The game window, its OpenGL context, and the keyboard and mouse.
namespace client
{

const int WINDOW_WIDTH = 1280;
const int WINDOW_HEIGHT = 720;	//16:9

bool OpenGameWindow(std::string& problem);
void CloseGameWindow();

// Collects input. False once the window has been closed.
bool PollWindow();
// What the player has done, oldest first. Whoever handles an event takes it off the list.
std::list<InputEvent>& InputEvents();
// The text that was last copied, in any program. Empty if it wasn't text.
std::string ClipboardText();
// Shows what's been drawn, and waits for the screen to be ready for another frame.
void PresentWindow();
}
