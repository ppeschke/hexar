#pragma once
#include <list>

#include "Message.h"

namespace client
{

class MessageQueue
{
public:
	MessageQueue();
	~MessageQueue();

	void Render();
	void Run(float deltaTime);

	void AddMessage(std::string msg, float seconds);

private:
	std::list<Message> messages;
	std::string bigMessageString;
	bool popped;
	bool added;
};

}
