#pragma once
#include <atomic>
#include <string>
#include "Network.h"

namespace client
{

// The client's side of a Network: connects in the background, asks for a seat, and passes comregs both ways.
// After a seat is given it doesn't reconnect, because the server can't give the same seat back yet.
class NetworkClient
{
public:
	NetworkClient(uint32_t address);
	~NetworkClient();

	// These do nothing until we have a seat.
	void SendChat(const std::string& message);
	void SendComreg(ComregType type, const void* comreg = nullptr, size_t size = 0);
	// The next thing for the game from the server, if there is one.
	bool NextMessage(LinkEntry& message);

	bool Seated() const { return seated; }
	// True once there's no point going on: the server refused us or, after giving us a seat, went away.
	// Read every message first: a server's last words can still be waiting.
	bool Ended();
	std::string WhyEnded() const { return why; }

private:
	static unsigned int __stdcall ConnectThreadProc(void*);
	void ConnectLoop();

	Network network;
	uintptr_t connectThread;
	uintptr_t stop;		// set by the destructor so the connect thread ends at once
	std::atomic<bool> seated;
	std::atomic<bool> ended;
	std::string why;
};
}
