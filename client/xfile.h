#pragma once
#include <string>
#include <vector>
#include <glm/glm.hpp>

namespace client
{

struct XMesh
{
	std::vector<float> vertices;	// triangles: position (x, y, z) then normal (x, y, z) for each corner
	glm::vec3 emissive = glm::vec3(0.0f);	// from the first material; the game sets the color itself
};

// Reads a DirectX text (.x) model: its frames, meshes, normals and first material, with the frames'
// transforms applied. That's all Hexar's models use: textures, animation and skinning are skipped, and
// binary or compressed files aren't supported. False if it can't be read; problem says why.
bool LoadXFile(const std::string& path, XMesh& mesh, std::string& problem);
}
