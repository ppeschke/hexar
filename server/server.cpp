#include "server.h"
#include "game.h"
#include "rotator.h"
#include <iostream>
using namespace std;

#define MESSAGE_POLL_MS 100

void doAction(const LinkEntry& link, unsigned int clientNum, server* Server);

namespace
{
	const char noSession[8] = {};

	NetworkMessage OneComreg(ComregType type, const void* comreg, size_t size)
	{
		NetworkMessage msg;
		SetUpNetworkMessage(&msg, noSession, noSession);
		AddComreg(&msg, type, comreg, size);
		return msg;
	}
}

server::server(unsigned short players) : thegame(players), network(nSERVER, 0)
{
	running = false;
	seatsOpen = true;
	for (int i = 0; i < MAX_PLAYERS; ++i)
		seated[i] = false;

	if (players < 1 || players > MAX_PLAYERS)
	{
		cout << "The game needs 1 to " << (int)MAX_PLAYERS << " players." << endl;
		return;
	}
	network.SetPlayers(static_cast<uint8_t>(players));
	running = network.Startup() && network.Listen();
}

server::~server(void)
{
}

void server::Send(const string& text, unsigned int clientNum)
{
	SendComreg(clientNum, ctSTRING, text.data(), text.size());
}

void server::Broadcast(const string& text)
{
	BroadcastComreg(ctSTRING, text.data(), text.size());
}

void server::SendComreg(unsigned int clientNum, ComregType type, const void* comreg, size_t size)
{
	if (clientNum < MAX_PLAYERS)
		network.Send(static_cast<uint8_t>(clientNum), OneComreg(type, comreg, size));
}

void server::BroadcastComreg(ComregType type, const void* comreg, size_t size)
{
	network.Broadcast(OneComreg(type, comreg, size));
}

int server::ActiveClients()
{
	int count = 0;
	for (int i = 0; i < MAX_PLAYERS; ++i)
	{
		if (seated[i])
			++count;
	}
	return count;
}

int server::SeatForSocket(SOCKET s)
{
	for (int i = 0; i < MaxClients(); ++i)
	{
		if (network.GetSocket(static_cast<uint8_t>(i)) == s)
			return i;
	}
	return -1;
}

void server::handleMessages()
{
	if (network.WaitForMessage(MESSAGE_POLL_MS))
	{
		NetworkMessage nm;
		while (network.GetNetworkMessage(nm))
			ProcessMessage(nm);
	}
	CheckConnections();
}

void server::ProcessMessage(const NetworkMessage& nm)
{
	for (const LinkEntry& link : nm.comregs)
	{
		if (ctJOINGAME == link.header.linkType)
		{
			HandleJoin(nm.hSocket);
			continue;
		}

		// Only someone with a seat gets a say.
		int seat = SeatForSocket(nm.hSocket);
		if (seat < 0)
			continue;
		if (ctSTRING == link.header.linkType)
			HandleChat(link.AsString().substr(0, MAX_TEXT_LENGTH), seat);
		else
			doAction(link, seat, this);
	}
}

void server::HandleJoin(SOCKET s)
{
	if (SeatForSocket(s) >= 0)
		return;	// already seated

	// Notice anyone who has just left first, so their seat is announced as free before it's given away.
	CheckConnections();

	int seat = -1;
	for (int i = 0; seatsOpen && i < MaxClients(); ++i)
	{
		if (!seated[i])
		{
			seat = i;
			break;
		}
	}

	NetworkMessage msg;
	SetUpNetworkMessage(&msg, noSession, noSession);
	if (seat < 0)
	{
		string why = seatsOpen ? "This game is full." : "This game is already under way.";
		AddComreg(&msg, ctJOINREFUSED, why.data(), why.size());
		network.SendToSocket(s, msg);	// the client closes the connection once it has read this
		return;
	}

	if (!network.AssignPlayer(s, static_cast<uint8_t>(seat)))
		return;	// it disconnected before we got to it
	seated[seat] = true;

	JoinGame jg = { static_cast<uint8_t>(seat), static_cast<uint8_t>(MaxClients()) };
	AddComreg(&msg, ctJOINGAME, &jg, sizeof(jg));
	network.Send(static_cast<uint8_t>(seat), msg);

	cout << "Player " << seat + 1 << " has connected." << endl;
	Broadcast("Player " + to_string(seat + 1) + " has connected. Welcome!");
}

void server::CheckConnections()
{
	bool someoneLeft = false;
	for (int i = 0; i < MaxClients() && i < MAX_PLAYERS; ++i)
	{
		if (seated[i] && !network.IsConnected(static_cast<uint8_t>(i)))
		{
			seated[i] = false;
			someoneLeft = true;
			cout << "Player " << i + 1 << " has disconnected." << endl;
			Broadcast("Player " + to_string(i + 1) + " has disconnected.");
		}
	}
	if (someoneLeft && empty())
		running = false;
}

void server::HandleChat(const string& text, unsigned int clientNum)
{
	if (text.empty())
		return;
	static const string colorNames[7] = { "White", "Red", "Green", "Blue", "Yellow", "Orange", "Cyan" };
	color c = thegame.players[clientNum].c;
	Broadcast(c != white ? colorNames[(int)c] + ": " + text : text);
}
