#include "xfile.h"
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <glm/gtc/type_ptr.hpp>
using namespace std;

namespace client
{
namespace
{

// Throws runtime_error when the file isn't what it should be; LoadXFile catches it.
class Parser
{
public:
	Parser(const string& _text, XMesh& _mesh) : text(_text), at(16), mesh(_mesh), haveMaterial(false) {}	// 16: past the header

	void Run()
	{
		string word;
		while (Next(word))
			Object(word, glm::mat4(1.0f));
	}

private:
	// The next word, brace or quoted string. Commas and semicolons only separate things, so they're skipped.
	bool Next(string& token)
	{
		while (at < text.size())
		{
			char c = text[at];
			if ('#' == c || ('/' == c && at + 1 < text.size() && '/' == text[at + 1]))
			{
				while (at < text.size() && '\n' != text[at])
					++at;
			}
			else if (isspace(static_cast<unsigned char>(c)) || ',' == c || ';' == c)
				++at;
			else
				break;
		}
		if (at >= text.size())
			return false;

		size_t start = at++;
		if ('{' == text[start] || '}' == text[start])
		{
			token = text[start];
			return true;
		}
		if ('"' == text[start])
		{
			while (at < text.size() && '"' != text[at])
				++at;
			if (at < text.size())
				++at;
		}
		else
		{
			while (at < text.size() && !isspace(static_cast<unsigned char>(text[at])) && !strchr(",;{}\"", text[at]))
				++at;
		}
		token = text.substr(start, at - start);
		return true;
	}

	string Need()
	{
		string token;
		if (!Next(token))
			throw runtime_error("it ends too soon");
		return token;
	}

	float Number()
	{
		string token = Need();
		char* end = nullptr;
		float value = strtof(token.c_str(), &end);
		if (end == token.c_str() || '\0' != *end)
			throw runtime_error("expected a number but found \"" + token + "\"");
		return value;
	}

	// A count or an index, which must be below `limit`.
	size_t Whole(size_t limit)
	{
		float value = Number();
		if (value < 0.0f || value >= static_cast<float>(limit))
			throw runtime_error("a count or index is out of range");
		return static_cast<size_t>(value);
	}

	glm::vec3 Vector()
	{
		float x = Number(), y = Number(), z = Number();
		return glm::vec3(x, y, z);
	}

	// Called just after a "{".
	void SkipBlock()
	{
		for (int depth = 1; depth > 0; )
		{
			string token = Need();
			if ("{" == token)
				++depth;
			else if ("}" == token)
				--depth;
		}
	}

	void Open()	// an object's optional name, then its brace
	{
		string token = Need();
		while ("{" != token)
			token = Need();
	}

	// The objects inside another one, up to its closing brace.
	void Children(const glm::mat4& transform)
	{
		for (string token = Need(); "}" != token; token = Need())
			Object(token, transform);
	}

	void Object(const string& type, glm::mat4 transform)
	{
		if ("{" == type)	// a reference to a named object
		{
			SkipBlock();
			return;
		}
		Open();
		if ("Frame" == type)
		{
			for (string token = Need(); "}" != token; token = Need())
			{
				if ("FrameTransformMatrix" == token)
				{
					Open();
					float m[16];
					for (float& f : m)
						f = Number();
					SkipBlock();
					// DirectX writes matrices for row vectors, row by row. That's the same order in
					// memory as the matrix for column vectors, column by column, which GLM uses.
					transform = transform * glm::make_mat4(m);
				}
				else
					Object(token, transform);
			}
		}
		else if ("Mesh" == type)
			Mesh(transform);
		else if ("Material" == type)
		{
			for (int i = 0; i < 8; ++i)	// color (4), shininess and highlight color (3), which the game doesn't use
				Number();
			glm::vec3 emissive = Vector();
			if (!haveMaterial)
				mesh.emissive = emissive;
			haveMaterial = true;
			SkipBlock();
		}
		else if ("MeshMaterialList" == type)
		{
			Number();	// materials
			for (size_t faces = Whole(MAX_ITEMS); faces > 0; --faces)
				Number();
			Children(transform);
		}
		else
			SkipBlock();
	}

	typedef vector<vector<size_t>> Faces;

	Faces ReadFaces(size_t indexLimit)
	{
		Faces faces(Whole(MAX_ITEMS));
		for (vector<size_t>& face : faces)
		{
			face.resize(Whole(256));
			for (size_t& index : face)
				index = Whole(indexLimit);
		}
		return faces;
	}

	vector<glm::vec3> ReadVectors()
	{
		vector<glm::vec3> list(Whole(MAX_ITEMS));
		for (glm::vec3& v : list)
			v = Vector();
		return list;
	}

	void Mesh(const glm::mat4& transform)
	{
		vector<glm::vec3> positions = ReadVectors();
		Faces faces = ReadFaces(positions.size());
		vector<glm::vec3> normals;
		Faces normalFaces;
		for (string token = Need(); "}" != token; token = Need())
		{
			if ("MeshNormals" == token)
			{
				Open();
				normals = ReadVectors();
				normalFaces = ReadFaces(normals.size());
				SkipBlock();
			}
			else
				Object(token, transform);
		}

		glm::mat3 normalMatrix = glm::transpose(glm::inverse(glm::mat3(transform)));
		for (glm::vec3& v : positions)
			v = glm::vec3(transform * glm::vec4(v, 1.0f));

		for (size_t f = 0; f < faces.size(); ++f)
		{
			const vector<size_t>& face = faces[f];
			if (face.size() < 3)
				continue;
			bool hasNormals = f < normalFaces.size() && normalFaces[f].size() == face.size();
			glm::vec3 flat = glm::cross(positions[face[1]] - positions[face[0]], positions[face[2]] - positions[face[0]]);
			// a fan of triangles from the first corner
			for (size_t t = 1; t + 1 < face.size(); ++t)
			{
				for (size_t corner : { size_t(0), t, t + 1 })
				{
					glm::vec3 p = positions[face[corner]];
					glm::vec3 n = hasNormals ? normalMatrix * normals[normalFaces[f][corner]] : flat;
					if (glm::length(n) > 0.0f)
						n = glm::normalize(n);
					mesh.vertices.insert(mesh.vertices.end(), { p.x, p.y, p.z, n.x, n.y, n.z });
				}
			}
		}
	}

	static const size_t MAX_ITEMS = 1000000;	// more than this in one list means the file is corrupt

	const string& text;
	size_t at;
	XMesh& mesh;
	bool haveMaterial;
};
}

bool LoadXFile(const string& path, XMesh& mesh, string& problem)
{
	ifstream file(path, ios::binary);
	stringstream contents;
	if (!file || !(contents << file.rdbuf()))
	{
		problem = "Could not read the model " + path + ".";
		return false;
	}
	string text = contents.str();
	if (text.size() < 16 || 0 != text.compare(0, 4, "xof ") || 0 != text.compare(8, 4, "txt "))
	{
		problem = path + " isn't a text .x model.";
		return false;
	}

	mesh = XMesh();
	try
	{
		Parser(text, mesh).Run();
		if (mesh.vertices.empty())
			throw runtime_error("it has no mesh in it");
	}
	catch (const exception& e)
	{
		problem = "Could not load the model " + path + ": " + e.what() + ".";
		return false;
	}
	return true;
}
}
