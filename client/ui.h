#pragma once

// Everything around the board: whose turn it is, the players, the messages, the credits, and the buttons.
namespace client
{

class Game;

// What ButtonUnderPointer gives for the speaker, which isn't on the keyboard.
const char SOUND_BUTTON = 1;

// Draws it on top of the board, and notes where the buttons are.
void DrawUI(Game* thegame);
// Whether the player can still pick another server: only until they've had a seat.
bool MayChangeAddress(const Game* thegame);
// The key that the button under the pointer stands for, or 0 if there's no button there.
char ButtonUnderPointer(const Game* thegame);
}
