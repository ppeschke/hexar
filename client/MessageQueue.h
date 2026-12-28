#pragma once
#include <deque>
#include <string>

namespace client
{

// What the player is told in words.
class MessageQueue
{
public:
	void Run(float seconds);

	// Things that happened and chat. The last ones stay on screen.
	void AddMessage(const std::string& msg);
	const std::deque<std::string>& Log() const { return log; }

	// An answer to what the player just did, shown for a few seconds. Empty when there's none.
	void SetNotice(const std::string& msg);
	const std::string& Notice() const { return notice; }

private:
	std::deque<std::string> log;	// oldest first
	std::string notice;
	float noticeSeconds = 0.0f;		// how much longer it stays
};

}
