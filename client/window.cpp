#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include "window.h"
using namespace std;

#pragma comment(lib, "opengl32.lib")
#pragma comment(lib, "glfw3.lib")

namespace client
{
namespace
{
	GLFWwindow* window = nullptr;
	list<InputEvent> events;

	void PushKey(char c)
	{
		events.push_back(InputEvent(keyboard, c, 0.0f, 0.0f));
	}

	// The keys that aren't characters, as the codes the input handlers expect.
	void OnKey(GLFWwindow*, int key, int, int action, int mods)
	{
		if (GLFW_KEY_BACKSPACE == key && GLFW_RELEASE != action)	// repeats while held
			PushKey((char)8);
		if (GLFW_PRESS != action)
			return;
		switch (key)
		{
		case GLFW_KEY_ESCAPE:
			PushKey((char)27);
			break;
		case GLFW_KEY_TAB:
			PushKey((char)9);
			break;
		case GLFW_KEY_ENTER:
		case GLFW_KEY_KP_ENTER:
			PushKey((char)13);
			break;
		case GLFW_KEY_V:
			if (mods & GLFW_MOD_CONTROL)
				PushKey((char)22);	// what Ctrl+V is as a character
			break;
		}
	}

	void OnChar(GLFWwindow*, unsigned int codepoint)
	{
		if (codepoint >= 32 && codepoint <= 126)	// what the font has
			PushKey((char)codepoint);
	}

	// Where the pointer is, in the pixels everything is laid out in.
	void OnMouseMove(GLFWwindow*, double x, double y)
	{
		int width, height;
		glfwGetWindowSize(window, &width, &height);
		if (width > 0 && height > 0)
			events.push_back(InputEvent(mouse, '!', (float)(x * WINDOW_WIDTH / width), (float)(y * WINDOW_HEIGHT / height)));
	}

	// Outside the window it points at nothing.
	void OnMouseEnter(GLFWwindow*, int entered)
	{
		if (GLFW_FALSE == entered)
			events.push_back(InputEvent(mouse, '!', -1.0f, -1.0f));
	}

	// One event for every notch: a touchpad turns the wheel in much smaller steps.
	void OnScroll(GLFWwindow*, double, double y)
	{
		static double turned = 0.0;
		for (turned += y; turned >= 1.0; turned -= 1.0)
			events.push_back(InputEvent(mouse, '^', 0.0f, 0.0f));
		for (; turned <= -1.0; turned += 1.0)
			events.push_back(InputEvent(mouse, 'v', 0.0f, 0.0f));
	}

	void OnMouseButton(GLFWwindow*, int button, int action, int)
	{
		if (GLFW_MOUSE_BUTTON_LEFT == button && GLFW_RELEASE == action)
			events.push_back(InputEvent(mouse, 'c', 0.0f, 0.0f));
	}
}

bool OpenGameWindow(string& problem)
{
	if (!glfwInit())
	{
		problem = "The window library (GLFW) couldn't start.";
		return false;
	}
	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
	glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
	glfwWindowHint(GLFW_SAMPLES, 4);	// smooth edges
	window = glfwCreateWindow(WINDOW_WIDTH, WINDOW_HEIGHT, "Hexar", nullptr, nullptr);
	if (nullptr == window)
	{
		glfwTerminate();
		problem = "The game window couldn't be created (it needs OpenGL 3.3).";
		return false;
	}
	glfwMakeContextCurrent(window);
	glfwSwapInterval(1);
	if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
	{
		CloseGameWindow();
		problem = "OpenGL couldn't be loaded.";
		return false;
	}

	glfwSetKeyCallback(window, OnKey);
	glfwSetCharCallback(window, OnChar);
	glfwSetMouseButtonCallback(window, OnMouseButton);
	glfwSetScrollCallback(window, OnScroll);
	glfwSetCursorPosCallback(window, OnMouseMove);
	glfwSetCursorEnterCallback(window, OnMouseEnter);
	return true;
}

void CloseGameWindow()
{
	if (window)
		glfwDestroyWindow(window);
	window = nullptr;
	events.clear();
	glfwTerminate();
}

bool PollWindow()
{
	glfwPollEvents();
	return !glfwWindowShouldClose(window);
}

list<InputEvent>& InputEvents()
{
	return events;
}

string ClipboardText()
{
	const char* text = glfwGetClipboardString(window);	// null when it isn't text
	return text ? text : "";
}

void PresentWindow()
{
	glfwSwapBuffers(window);
	int width, height;
	glfwGetFramebufferSize(window, &width, &height);
	glViewport(0, 0, width, height);
}
}
