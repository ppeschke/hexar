#pragma once
#include <glm/glm.hpp>

namespace client
{

// A mesh in graphics memory, ready to draw.
struct MODEL
{
	unsigned int vao = 0;
	unsigned int vbo = 0;
	int vertexCount = 0;
	glm::vec3 emissive = glm::vec3(0.0f);
	int modelNum = 0;
};

// Frees its graphics memory (renderer.cpp). Needs the window to still be open.
void FreeModel(MODEL* Model);
}
