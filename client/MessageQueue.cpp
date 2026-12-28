#include "MessageQueue.h"
#include "renderer.h"
using namespace std;

namespace client
{


MessageQueue::MessageQueue()
{
	popped = false;
	added = false;
}

MessageQueue::~MessageQueue()
{
}

void MessageQueue::Render()
{
	drawMessages(bigMessageString);
}

void MessageQueue::Run(float seconds)
{
	//update timers for messages
	for(auto index = messages.begin(); index != messages.end(); ++index)
		index->Run(seconds);

	//remove expired messages
	while(!messages.empty() && messages.front().isExpired())
	{
		messages.pop_front();
		popped = true;
	}

	if(popped || added)
	{
		bigMessageString = "";
		for(auto index = messages.begin(); index != messages.end(); ++index)
		{
			bigMessageString += (*index).getMessage() + '\n';
		}
		popped = added = false;
	}
}

void MessageQueue::AddMessage(string msg, float seconds)
{
	messages.push_back(Message(msg, seconds));
	added = true;
}
}
