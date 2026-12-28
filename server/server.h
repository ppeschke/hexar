#pragma once
#include <string>
#include "game.h"
#include "player.h"
#include "Network.h"

std::string ColorName(color c);

class server
{
public:
	server(unsigned short players);
	~server(void);

	// Waits briefly for messages, then handles everything that has arrived and notices dropped players.
	void handleMessages();
	bool empty() { return 0 == ActiveClients(); }
	// False if the network failed to start, or once everyone who joined has left or the program is ending.
	bool isRunning() { return running && !WaitForQuit(0); }
	Game* getGame() { return &thegame; }

	// A line of text for the player to read.
	void Send(const std::string& text, unsigned int clientNum);
	void Broadcast(const std::string& text);
	void SendComreg(unsigned int clientNum, ComregType type, const void* comreg = nullptr, size_t size = 0);
	void BroadcastComreg(ComregType type, const void* comreg = nullptr, size_t size = 0);
	int MaxClients() { return thegame.playerNum; }
	int ActiveClients();
	bool Connected(int seat) { return seated[seat]; }
	std::string PlayerName(int seat);	// their color once they have one, or else "Player 1"
	// Once the game starts, nobody new gets in. A player who leaves keeps their seat, and can come back to it.
	void CloseSeats() { seatsOpen = false; }

private:
	void ProcessMessage(const NetworkMessage& nm);
	void HandleJoin(SOCKET s, const JoinGame& request);
	void HandleChat(const std::string& text, unsigned int clientNum);
	void CheckConnections();
	void SendStatus();
	int SeatForSocket(SOCKET s);

	Game thegame;
	Network network;
	bool running;
	bool seatsOpen;
	bool seated[MAX_PLAYERS];	// who we think is connected; CheckConnections compares it with the network
	GameStatus lastStatus;		// what everyone was last told
	char gameSession[8];
	char sessions[MAX_PLAYERS][8];	// each seat's own; empty until someone has had it
};
