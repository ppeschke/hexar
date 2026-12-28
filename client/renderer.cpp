#include <glad/glad.h>
#include "renderer.h"
#include "window.h"
#include "xfile.h"
#include "Font.h"
#include "Shader.h"
#include "TextRenderer.h"
#include "common.h"
#include <algorithm>
#include <vector>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
using namespace std;

#define GAME_FONT "RobotoCondensed-VariableFont_wght.ttf"

namespace client
{
namespace
{
	glm::vec4 ColorOf(color c)
	{
		static const glm::vec4 colors[] = {
			{ 1.0f, 1.0f, 1.0f, 1.0f },	//white
			{ 1.0f, 0.0f, 0.0f, 1.0f },	//red
			{ 0.0f, 1.0f, 0.0f, 1.0f },	//green
			{ 0.0f, 0.0f, 1.0f, 1.0f },	//blue
			{ 1.0f, 1.0f, 0.0f, 1.0f },	//yellow
			{ 1.0f, 0.5f, 0.0f, 1.0f },	//orange
			{ 0.0f, 1.0f, 1.0f, 1.0f },	//cyan
		};
		return colors[c >= white && c <= cyan ? c : white];
	}

	Shader* modelShader = nullptr;
	Shader* shapeShader = nullptr;
	Shader* glowShader = nullptr;
	TextRenderer text;

	Font fonts[TEXT_STYLES];
	const struct { unsigned int size, weight; } fontSizes[TEXT_STYLES] = {	// in the order of TextStyle
		{ 15, 400 }, { 17, 400 }, { 18, 400 }, { 20, 400 }, { 20, 700 }, { 17, 700 }, { 36, 700 }, { 44, 700 }, { 46, 700 },
	};

	glm::mat4 projection(1.0f);
	glm::mat4 view(1.0f);

	unsigned int shapeVao = 0, shapeVbo = 0;
	unsigned int glowVao = 0, glowVbo = 0;

	void DrawTriangles(const vector<glm::vec2>& corners, const Paint& paint)
	{
		if (corners.empty())
			return;
		shapeShader->use();
		shapeShader->setVec4("color", paint);
		glBindVertexArray(shapeVao);
		glBindBuffer(GL_ARRAY_BUFFER, shapeVbo);
		glBufferData(GL_ARRAY_BUFFER, corners.size() * sizeof(glm::vec2), corners.data(), GL_DYNAMIC_DRAW);
		glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(corners.size()));
	}
}

bool InitGraphics(string& problem)
{
	modelShader = new Shader(AssetPath("model.vs").c_str(), AssetPath("model.fs").c_str());
	shapeShader = new Shader(AssetPath("text.vs").c_str(), AssetPath("shape.fs").c_str());
	glowShader = new Shader(AssetPath("text.vs").c_str(), AssetPath("glow.fs").c_str());
	for (Shader* shader : { modelShader, shapeShader, glowShader })
	{
		if (!shader->ok)
		{
			problem = shader->problem;
			return false;
		}
	}
	if (!text.Init())
	{
		problem = text.problem;
		return false;
	}
	string font = AssetPath(GAME_FONT);
	for (int i = 0; i < TEXT_STYLES; ++i)
	{
		if (!fonts[i].Load(font.c_str(), fontSizes[i].size, fontSizes[i].weight))
		{
			problem = "Could not load the font " + font + ".";
			return false;
		}
	}

	glGenVertexArrays(1, &shapeVao);
	glGenBuffers(1, &shapeVbo);
	glBindVertexArray(shapeVao);
	glBindBuffer(GL_ARRAY_BUFFER, shapeVbo);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(glm::vec2), (void*)0);
	glEnableVertexAttribArray(0);

	glm::mat4 ortho = glm::ortho(0.0f, static_cast<float>(WINDOW_WIDTH), 0.0f, static_cast<float>(WINDOW_HEIGHT));
	text.SetProjection(ortho);
	shapeShader->use();
	shapeShader->setPointer("ortho", glm::value_ptr(ortho));
	// shapes count down from the top of the window, and OpenGL counts up
	glm::mat4 flip = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, WINDOW_HEIGHT, 0.0f));
	shapeShader->setPointer("movement", glm::value_ptr(glm::scale(flip, glm::vec3(1.0f, -1.0f, 1.0f))));

	glowShader->use();
	glowShader->setPointer("ortho", glm::value_ptr(ortho));
	// a square around the middle, with the same numbers as picture coordinates
	const float square[] = { -1, -1, 1, -1, -1, 1, -1, 1, 1, -1, 1, 1 };
	glGenVertexArrays(1, &glowVao);
	glGenBuffers(1, &glowVbo);
	glBindVertexArray(glowVao);
	glBindBuffer(GL_ARRAY_BUFFER, glowVbo);
	glBufferData(GL_ARRAY_BUFFER, sizeof(square), square, GL_STATIC_DRAW);
	for (int attribute = 0; attribute < 2; ++attribute)
	{
		glVertexAttribPointer(attribute, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
		glEnableVertexAttribArray(attribute);
	}

	// Left-handed, like the Direct3D version, so the board isn't mirrored.
	projection = glm::perspectiveLH_NO(glm::radians(45.0f),
		static_cast<float>(WINDOW_WIDTH) / WINDOW_HEIGHT, 1.0f, 150.0f);
	modelShader->use();
	modelShader->setPointer("projection", glm::value_ptr(projection));
	AdjustCamera(1.5f, 30.0f, 10.0f);
	return true;
}

void CloseGraphics()
{
	glDeleteBuffers(1, &shapeVbo);
	glDeleteVertexArrays(1, &shapeVao);
	glDeleteBuffers(1, &glowVbo);
	glDeleteVertexArrays(1, &glowVao);
	glowVbo = glowVao = shapeVbo = shapeVao = 0;
	for (Font& font : fonts)
		font.Release();
	text.Shutdown();
	delete modelShader;
	delete shapeShader;
	delete glowShader;
	modelShader = shapeShader = glowShader = nullptr;
}

bool LoadModel(MODEL* Model, const char* file, int modelNum, string& problem)
{
	XMesh mesh;
	if (!LoadXFile(AssetPath(file), mesh, problem))
		return false;

	Model->modelNum = modelNum;
	Model->emissive = mesh.emissive;
	Model->vertexCount = static_cast<int>(mesh.vertices.size() / 6);
	glGenVertexArrays(1, &Model->vao);
	glGenBuffers(1, &Model->vbo);
	glBindVertexArray(Model->vao);
	glBindBuffer(GL_ARRAY_BUFFER, Model->vbo);
	glBufferData(GL_ARRAY_BUFFER, mesh.vertices.size() * sizeof(float), mesh.vertices.data(), GL_STATIC_DRAW);
	// position, then normal
	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
	glEnableVertexAttribArray(1);
	glBindVertexArray(0);
	return true;
}

void FreeModel(MODEL* Model)
{
	glDeleteBuffers(1, &Model->vbo);
	glDeleteVertexArrays(1, &Model->vao);
	Model->vbo = Model->vao = 0;
}

void StartRender()
{
	glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
	glEnable(GL_DEPTH_TEST);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void EndRender()
{
	PresentWindow();
}

void AdjustCamera(float x, float y, float z, float lookAtX, float lookAtZ)
{
	view = glm::lookAtLH(glm::vec3(lookAtX + x, y, lookAtZ + z), glm::vec3(lookAtX, 0.0f, lookAtZ), glm::vec3(0.0f, 1.0f, 0.0f));
	modelShader->use();
	modelShader->setPointer("view", glm::value_ptr(view));
}

bool PixelToBoard(float pixelX, float pixelY, float& x, float& z)
{
	if (pixelX < 0 || pixelY < 0 || pixelX >= WINDOW_WIDTH || pixelY >= WINDOW_HEIGHT)
		return false;
	// The line of sight through the pixel, from the near plane to the far one.
	glm::vec4 viewport(0.0f, 0.0f, WINDOW_WIDTH, WINDOW_HEIGHT);
	glm::vec3 start = glm::unProjectNO(glm::vec3(pixelX, WINDOW_HEIGHT - pixelY, 0.0f), view, projection, viewport);
	glm::vec3 end = glm::unProjectNO(glm::vec3(pixelX, WINDOW_HEIGHT - pixelY, 1.0f), view, projection, viewport);
	if (start.y <= 0.0f || end.y >= 0.0f)
		return false;
	glm::vec3 hit = glm::mix(start, end, start.y / (start.y - end.y));
	x = hit.x;
	z = hit.z;
	return true;
}

bool BoardToPixel(float x, float y, float z, glm::vec2& pixel)
{
	glm::vec4 viewport(0.0f, 0.0f, WINDOW_WIDTH, WINDOW_HEIGHT);
	glm::vec3 at = glm::projectNO(glm::vec3(x, y, z), view, projection, viewport);
	pixel = glm::vec2(at.x, WINDOW_HEIGHT - at.y);
	return at.z > 0.0f && at.z < 1.0f;
}

static void PlaceModel(const MODEL* Model, float x, float y, float z, float scale, float rotation, const Paint& paint, bool even)
{
	glm::mat4 world = glm::translate(glm::mat4(1.0f), glm::vec3(x, y, z));
	world = glm::rotate(world, rotation, glm::vec3(0.0f, 1.0f, 0.0f));
	world = glm::scale(world, glm::vec3(scale));

	modelShader->use();
	modelShader->setPointer("world", glm::value_ptr(world));
	modelShader->setVec4("diffuse", paint);
	modelShader->setVec4("emissive", glm::vec4(Model->emissive, 0.0f));
	modelShader->setBool("even", even);
	glBindVertexArray(Model->vao);
}

void DrawModel(const MODEL* Model, float x, float y, float z, float scale, float rotation, color c)
{
	if (nullptr == Model)
		return;
	PlaceModel(Model, x, y, z, scale, rotation, ColorOf(c), false);
	glDrawArrays(GL_TRIANGLES, 0, Model->vertexCount);
}

void DrawPiece(const MODEL* Model, float x, float y, float z, float scale, float rotation, color c)
{
	if (nullptr == Model)
		return;
	// The outline is the same thing in black, shifted a little in every direction, with the real one on top.
	const float outline = 1.6f;	// pixels
	const float slant = 0.7071f;
	const glm::vec2 shifts[] = { { 1, 0 }, { slant, slant }, { 0, 1 }, { -slant, slant }, { -1, 0 }, { -slant, -slant }, { 0, -1 }, { slant, -slant } };
	PlaceModel(Model, x, y, z, scale, rotation, Paint(0.0f, 0.0f, 0.0f, 1.0f), true);
	glDepthMask(GL_FALSE);
	for (const glm::vec2& shift : shifts)
	{
		modelShader->setVec2("nudge", shift * outline * 2.0f / glm::vec2(WINDOW_WIDTH, WINDOW_HEIGHT));
		glDrawArrays(GL_TRIANGLES, 0, Model->vertexCount);
	}
	glDepthMask(GL_TRUE);
	modelShader->setVec2("nudge", glm::vec2(0.0f));

	PlaceModel(Model, x, y, z, scale, rotation, glm::mix(ColorOf(c), Paint(1.0f), 0.7f), true);
	glDrawArrays(GL_TRIANGLES, 0, Model->vertexCount);
}

void LightBoard(float usual, const vector<glm::vec4>& flares)
{
	modelShader->use();
	modelShader->setFloat("usual", usual);
	for (size_t i = 0; i < 4; ++i)
		modelShader->setVec4("flares[" + to_string(i) + "]", i < flares.size() ? flares[i] : glm::vec4(0.0f));
}

void DrawGlow(const glm::vec3& at, float radius, const glm::vec3& color, float strength)
{
	glm::vec2 middle, side;
	if (!BoardToPixel(at.x, at.y, at.z, middle) || !BoardToPixel(at.x + radius, at.y, at.z, side))
		return;
	const float size = glm::length(side - middle);
	glm::mat4 place = glm::translate(glm::mat4(1.0f), glm::vec3(middle.x, WINDOW_HEIGHT - middle.y, 0.0f));
	place = glm::scale(place, glm::vec3(size, size, 1.0f));
	glowShader->use();
	glowShader->setPointer("movement", glm::value_ptr(place));
	glowShader->setVec4("color", glm::vec4(color, strength));
	glDisable(GL_DEPTH_TEST);
	glEnable(GL_BLEND);
	glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);	// the shader has multiplied the color by its strength already
	glBindVertexArray(glowVao);
	glDrawArrays(GL_TRIANGLES, 0, 6);
	glDisable(GL_BLEND);
	glEnable(GL_DEPTH_TEST);
}

void StartUI()
{
	glDisable(GL_DEPTH_TEST);
}

void DrawWords(TextStyle style, const string& words, float x, float baseline, const Paint& paint, Align align)
{
	TextRenderer::Align side = (alignLEFT == align ? TextRenderer::LEFT : (alignCENTER == align ? TextRenderer::CENTER : TextRenderer::RIGHT));
	text.DrawString(glm::mat4(1.0f), fonts[style], words, x, WINDOW_HEIGHT - baseline, paint, side);
}

float WordsWidth(TextStyle style, const string& words)
{
	return static_cast<float>(fonts[style].MeasureText(words));
}

vector<string> WrapWords(TextStyle style, const string& words, float width)
{
	return fonts[style].WrapText(words, static_cast<int>(width));
}

void FillShape(const Shape& shape, const Paint& paint)
{
	vector<glm::vec2> corners;
	for (size_t i = 2; i < shape.size(); ++i)
		corners.insert(corners.end(), { shape[0], shape[i - 1], shape[i] });
	DrawTriangles(corners, paint);
}

void OutlineShape(const Shape& shape, float width, const Paint& paint, bool dashed)
{
	const size_t count = shape.size();
	if (count < 3)
		return;
	// Each corner becomes two, half the width to either side along the line that splits it.
	vector<glm::vec2> inner, outer;
	for (size_t i = 0; i < count; ++i)
	{
		glm::vec2 before = glm::normalize(shape[i] - shape[(i + count - 1) % count]);
		glm::vec2 after = glm::normalize(shape[(i + 1) % count] - shape[i]);
		glm::vec2 side = glm::normalize(glm::vec2(before.y + after.y, -before.x - after.x));
		side *= width / 2 / glm::dot(side, glm::vec2(before.y, -before.x));
		outer.push_back(shape[i] + side);
		inner.push_back(shape[i] - side);
	}
	vector<glm::vec2> corners;
	for (size_t i = 0; i < count; ++i)
	{
		const size_t next = (i + 1) % count;
		// a dash about twice as long as the gap after it, and the same number on every side
		const int dashes = (dashed ? max(2, static_cast<int>(glm::length(shape[next] - shape[i]) / (4 * width) + 0.5f)) : 1);
		for (int d = 0; d < dashes; ++d)
		{
			const float from = static_cast<float>(d) / dashes, to = from + (dashed ? 0.6f : 1.0f) / dashes;
			glm::vec2 a = glm::mix(outer[i], outer[next], from), b = glm::mix(outer[i], outer[next], to);
			glm::vec2 c = glm::mix(inner[i], inner[next], from), e = glm::mix(inner[i], inner[next], to);
			corners.insert(corners.end(), { a, c, b, b, c, e });
		}
	}
	DrawTriangles(corners, paint);
}
}
