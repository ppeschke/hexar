#pragma once
#include <string>
#include <vector>
#include <glm/glm.hpp>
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
// Looks at (lookAtX, 0, lookAtZ), with the camera at x, y, z from there.
void AdjustCamera(float x, float y, float z, float lookAtX = 0.0f, float lookAtZ = 0.0f);
void DrawModel(const MODEL* Model, float x, float y, float z, float scale, float rotation, color c);
// For what stands on the tiles: paler than they are and with a dark outline, so it shows up on its own color.
// Draw the tiles first.
void DrawPiece(const MODEL* Model, float x, float y, float z, float scale, float rotation, color c);

// How bright the board is by its usual light, and the flares that light it too: where they are, and how strongly each
// burns (w), from 0 to 1. Only the first four count.
void LightBoard(float usual, const std::vector<glm::vec4>& flares);
// A round, soft light. Its radius is in the board's units. Nothing hides it, so draw it after the models.
void DrawGlow(const glm::vec3& at, float radius, const glm::vec3& color, float strength);

// Where the board (at height 0) is under a pixel, counted from the window's top left corner. False if the
// pixel is outside the window or looks past the board.
bool PixelToBoard(float pixelX, float pixelY, float& x, float& z);
// The other way around. False if the spot is behind the camera or too far away.
bool BoardToPixel(float x, float y, float z, glm::vec2& pixel);

// Text and flat shapes, in pixels from the window's top left corner. Call StartUI after the models, before any of them.
typedef glm::vec4 Paint;				// red, green, blue and opacity, from 0 to 1
typedef std::vector<glm::vec2> Shape;	// the corners, in order around it; it mustn't have dents

enum TextStyle { tsSMALL, tsNOTE, tsTEXT, tsNAME, tsNAMEBOLD, tsLABEL, tsHEADLINE, tsTITLE, tsCREDITS, TEXT_STYLES };
enum Align { alignLEFT, alignCENTER, alignRIGHT };

void StartUI();
void DrawWords(TextStyle style, const std::string& words, float x, float baseline, const Paint& paint, Align align = alignLEFT);
float WordsWidth(TextStyle style, const std::string& words);
std::vector<std::string> WrapWords(TextStyle style, const std::string& words, float width);
void FillShape(const Shape& shape, const Paint& paint);
// The line is centered on the shape's edge.
void OutlineShape(const Shape& shape, float width, const Paint& paint, bool dashed = false);
}
