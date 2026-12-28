#pragma once
#include <string>

namespace client
{

class Message
{
public:
	Message(std::string msg, float seconds);
	~Message();

	void Run(float deltaTime);
	bool isExpired();
	std::string getMessage();

private:
	std::string msg;
	float secondsTimer;
	bool expired;
};

}
