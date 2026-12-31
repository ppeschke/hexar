#pragma once
#include <atomic>
#include <string>
#include "Network.h"
#include "SessionFile.h"

namespace client
{

// The client's side of a Network: connects in the background, asks for a seat, and passes comregs both ways.
// If the connection is lost it keeps trying to get the same seat back.
class NetworkClient
{
public:
	NetworkClient(uint32_t address);
	~NetworkClient();

	// The server's address, 0 for none yet. Changing it gives up on the one before.
	void SetAddress(uint32_t address);
	uint32_t Address() const { return network.Address(); }

	// These do nothing while we don't have a seat.
	void SendChat(const std::string& message);
	void SendComreg(ComregType type, const void* comreg = nullptr, size_t size = 0);
	// The next thing for the game from the server, if there is one.
	bool NextMessage(LinkEntry& message);

	// False again while the connection is lost.
	bool Seated() { return seated && network.IsConnected(0); }
	// True once there's no point going on: the server refused us.
	bool Ended() const { return ended; }
	// Which seat we have, from 0; -1 before the first one.
	int Seat() const { return seat; }
	std::string WhyEnded() const { return why; }

private:
	static unsigned int __stdcall ConnectThreadProc(void*);
	void ConnectLoop();
	void AskForSeat();
	void TakeSeat(const JoinGame& jg);

	Network network;
	SessionFile file;
	uintptr_t sessionLock;	// guards the two sessions
	char gameSession[8];	// both empty until we've had a seat
	char clientSession[8];
	std::atomic<uint64_t> retryAt;	// after a ctSEATBUSY: don't reconnect before this (GetTicks)
	uintptr_t connectThread;
	uintptr_t stop;		// set by the destructor so the connect thread ends at once
	std::atomic<bool> seated;
	std::atomic<bool> ended;
	std::string why;
	int seat = -1;
};
}
