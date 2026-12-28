#include <glad/glad.h>
#include "renderer.h"
#include "window.h"
#include "xfile.h"
#include "Font.h"
#include "Shader.h"
#include "TextRenderer.h"
#include "common.h"
#include <vector>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "stb_image.h"
using namespace std;

#define GAME_FONT "RobotoCondensed-VariableFont_wght.ttf"

namespace client
{
namespace
{
	const glm::vec4 YELLOW(1.0f, 1.0f, 0.0f, 1.0f);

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
	Shader* imageShader = nullptr;
	TextRenderer text;
	Font messageFont;
	Font creditsFont;

	glm::mat4 projection(1.0f);
	glm::mat4 view(1.0f);

	unsigned int chatTexture = 0;
	int chatWidth = 0, chatHeight = 0;
	unsigned int imageVao = 0, imageVbo = 0;

	bool LoadImageFile(const char* file, unsigned int& texture, int& width, int& height, string& problem)
	{
		string path = AssetPath(file);
		int channels;
		unsigned char* pixels = stbi_load(path.c_str(), &width, &height, &channels, 4);
		if (nullptr == pixels)
		{
			problem = "Could not load the picture " + path + ": " + stbi_failure_reason() + ".";
			return false;
		}
		glGenTextures(1, &texture);
		glBindTexture(GL_TEXTURE_2D, texture);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
		stbi_image_free(pixels);
		return true;
	}

	void DrawImage(unsigned int texture, float left, float top, float width, float height)
	{
		float y1 = WINDOW_HEIGHT - top, y0 = y1 - height, right = left + width;
		float quad[] = {
			left, y1, 0.0f, 0.0f,	left, y0, 0.0f, 1.0f,	right, y1, 1.0f, 0.0f,
			right, y1, 1.0f, 0.0f,	left, y0, 0.0f, 1.0f,	right, y0, 1.0f, 1.0f,
		};
		imageShader->use();
		glBindTexture(GL_TEXTURE_2D, texture);
		glBindVertexArray(imageVao);
		glBindBuffer(GL_ARRAY_BUFFER, imageVbo);
		glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_DYNAMIC_DRAW);
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		glDrawArrays(GL_TRIANGLES, 0, 6);
		glDisable(GL_BLEND);
	}

	// Lines of text inside a box, wrapped to its width. Lines that would go past the bottom are left out.
	void DrawTextBox(const Font& font, const string& words, float left, float top, float right, float bottom, const glm::vec4& color)
	{
		float y = top;
		size_t start = 0;
		while (start < words.size())
		{
			size_t end = words.find('\n', start);
			if (string::npos == end)
				end = words.size();
			for (const string& line : font.WrapText(words.substr(start, end - start), static_cast<int>(right - left)))
			{
				if (y + font.LineHeight() > bottom)
					return;
				text.DrawString(glm::mat4(1.0f), font, line, left, WINDOW_HEIGHT - y - font.Ascender(), color);
				y += font.LineHeight();
			}
			start = end + 1;
		}
	}
}

bool InitGraphics(string& problem)
{
	modelShader = new Shader(AssetPath("model.vs").c_str(), AssetPath("model.fs").c_str());
	imageShader = new Shader(AssetPath("text.vs").c_str(), AssetPath("image.fs").c_str());
	for (Shader* shader : { modelShader, imageShader })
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
	if (!messageFont.Load(font.c_str(), 19) || !creditsFont.Load(font.c_str(), 27))
	{
		problem = "Could not load the font " + font + ".";
		return false;
	}
	if (!LoadImageFile("chatwindow.png", chatTexture, chatWidth, chatHeight, problem))
		return false;

	glGenVertexArrays(1, &imageVao);
	glGenBuffers(1, &imageVbo);
	glBindVertexArray(imageVao);
	glBindBuffer(GL_ARRAY_BUFFER, imageVbo);
	// position (x, y), then picture coordinates (u, v)
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
	glEnableVertexAttribArray(1);

	glm::mat4 ortho = glm::ortho(0.0f, static_cast<float>(WINDOW_WIDTH), 0.0f, static_cast<float>(WINDOW_HEIGHT));
	text.SetProjection(ortho);
	imageShader->use();
	imageShader->setPointer("ortho", glm::value_ptr(ortho));
	imageShader->setPointer("movement", glm::value_ptr(glm::mat4(1.0f)));
	imageShader->setInt("picture", 0);

	// Left-handed, like the Direct3D version, so the board isn't mirrored.
	projection = glm::perspectiveLH_NO(glm::radians(45.0f),
		static_cast<float>(WINDOW_WIDTH) / WINDOW_HEIGHT, 1.0f, 100.0f);
	modelShader->use();
	modelShader->setPointer("projection", glm::value_ptr(projection));
	AdjustCamera(1.5f, 30.0f, 10.0f);
	return true;
}

void CloseGraphics()
{
	glDeleteTextures(1, &chatTexture);
	glDeleteBuffers(1, &imageVbo);
	glDeleteVertexArrays(1, &imageVao);
	chatTexture = imageVbo = imageVao = 0;
	messageFont.Release();
	creditsFont.Release();
	text.Shutdown();
	delete modelShader;
	delete imageShader;
	modelShader = imageShader = nullptr;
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

void AdjustCamera(float x, float y, float z, float lookAtX)
{
	view = glm::lookAtLH(glm::vec3(lookAtX + x, y, z), glm::vec3(lookAtX, 0.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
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

bool OnScreen(float x, float z, float margin)
{
	glm::vec4 viewport(0.0f, 0.0f, WINDOW_WIDTH, WINDOW_HEIGHT);
	glm::vec3 at = glm::projectNO(glm::vec3(x, 0.0f, z), view, projection, viewport);
	return at.z > 0.0f && at.z < 1.0f && at.x >= margin && at.x <= WINDOW_WIDTH - margin
		&& at.y >= margin && at.y <= WINDOW_HEIGHT - margin;
}

void DrawModel(const MODEL* Model, float x, float y, float z, float scale, float rotation, color c)
{
	if (nullptr == Model)
		return;
	glm::mat4 world = glm::translate(glm::mat4(1.0f), glm::vec3(x, y, z));
	world = glm::rotate(world, rotation, glm::vec3(0.0f, 1.0f, 0.0f));
	world = glm::scale(world, glm::vec3(scale));

	modelShader->use();
	modelShader->setPointer("world", glm::value_ptr(world));
	modelShader->setVec4("diffuse", ColorOf(c));
	modelShader->setVec4("emissive", glm::vec4(Model->emissive, 0.0f));
	glBindVertexArray(Model->vao);
	glDrawArrays(GL_TRIANGLES, 0, Model->vertexCount);
}

void drawMessages(const string& words)
{
	glDisable(GL_DEPTH_TEST);
	DrawTextBox(messageFont, words, 0, 0, 256, 300, YELLOW);
}

void drawCredits(const string& words, color c)
{
	// pure blue is too dark to read as text on black
	glm::vec4 textColor = (blue == c ? glm::vec4(0.35f, 0.5f, 1.0f, 1.0f) : ColorOf(c));
	glDisable(GL_DEPTH_TEST);
	text.DrawString(glm::mat4(1.0f), creditsFont, words, WINDOW_WIDTH - 10.0f, 10.0f + creditsFont.Descender(), textColor, TextRenderer::RIGHT);
}

void drawChat(const string& words)
{
	glDisable(GL_DEPTH_TEST);
	DrawImage(chatTexture, 0, 576, static_cast<float>(chatWidth), static_cast<float>(chatHeight));
	DrawTextBox(messageFont, words, 10, 586, 331, WINDOW_HEIGHT, YELLOW);
}
}
