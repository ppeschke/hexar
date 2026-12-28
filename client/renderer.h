#pragma once
#include <string>
#include "color.h"
#include "model.h"

// The OpenGL drawing. Everything here needs the window to be open, on the thread that opened it.
namespace client
{

bool InitGraphics(std::string& problem);
void CloseGraphics();

// Loads a .x model from the assets folder.
bool LoadModel(MODEL* Model, const char* file, int modelNum, std::string& problem);

void StartRender();
void EndRender();
// Looks at (lookAtX, 0, 0), with the camera at x, y, z from there.
void AdjustCamera(float x, float y, float z, float lookAtX = 0.0f);
void DrawModel(const MODEL* Model, float x, float y, float z, float scale, float rotation, color c);

// Where the board (at height 0) is under a pixel, counted from the window's top left corner. False if the
// pixel is outside the window or looks past the board.
bool PixelToBoard(float pixelX, float pixelY, float& x, float& z);
// The other way around: whether a spot on the board is in the window, at least `margin` pixels from its edges.
bool OnScreen(float x, float z, float margin);

// Text and pictures, in pixels from the window's top left corner. Drawn on top of the models.
void drawMessages(const std::string& text);
void drawCredits(const std::string& text, color c);	// in the player's color
void drawChat(const std::string& text);
}
