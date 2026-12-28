#include "server.h"
#include "game.h"
#include "rotator.h"
#include <cstring>
#include <iostream>
#include <random>
using namespace std;

#define MESSAGE_POLL_MS 100

void doAction(const LinkEntry& link, unsigned int clientNum, server* Server);
void CatchUp(server* Server, int seat);

string ColorName(color c)
{
	static const string names[7] = { "White", "Red", "Green", "Blue", "Yellow", "Orange", "Cyan" };
	return names[(int)c];
}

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

	// 8 random letters and digits.
	void NewSession(char* session)
	{
		static const char letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
		random_device source;
		uniform_int_distribution<int> pick(0, sizeof(letters) - 2);
		for (int i = 0; i < 8; ++i)
			session[i] = letters[pick(source)];
	}
}

server::server(unsigned short players) : thegame(players), network(nSERVER, 0)
{
	running = false;
	seatsOpen = true;
	for (int i = 0; i < MAX_PLAYERS; ++i)
		seated[i] = false;
	memset(sessions, 0, sizeof(sessions));
	memset(&lastStatus, 0, sizeof(lastStatus));
	NewSession(gameSession);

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
	SendComreg(clientNum, ctNOTICE, text.data(), text.size());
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
	SendStatus();
}

void server::ProcessMessage(const NetworkMessage& nm)
{
	for (const LinkEntry& link : nm.comregs)
	{
		if (ctJOINGAME == link.header.linkType)
		{
			if (const JoinGame* request = link.As<JoinGame>())
				HandleJoin(nm.hSocket, *request);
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

void server::HandleJoin(SOCKET s, const JoinGame& request)
{
	if (SeatForSocket(s) >= 0)
		return;	// already seated

	// Notice anyone who has just left first, so their seat is announced as free before it's given away.
	CheckConnections();

	// Someone who had a seat in this game gets it back. A session from another game just counts as a first join.
	int seat = -1;
	bool rejoin = false;
	if ('\0' != request.clientSession[0] && 0 == memcmp(request.gameSession, gameSession, 8))
	{
		for (int i = 0; i < MaxClients(); ++i)
		{
			if (0 == memcmp(request.clientSession, sessions[i], 8))
			{
				seat = i;
				rejoin = true;
			}
		}
	}
	for (int i = 0; seat < 0 && seatsOpen && i < MaxClients(); ++i)
	{
		if (!seated[i])
			seat = i;
	}

	NetworkMessage msg;
	SetUpNetworkMessage(&msg, noSession, noSession);
	if (rejoin && seated[seat])
	{
		// Their old connection may have died without closing, so find out.
		AddComreg(&msg, ctSEATBUSY, nullptr, 0);
		network.SendToSocket(s, msg);
		network.Probe(static_cast<uint8_t>(seat));
		return;
	}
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
	if (!rejoin)
		NewSession(sessions[seat]);

	JoinGame jg = { static_cast<uint8_t>(seat), static_cast<uint8_t>(MaxClients()) };
	memcpy(jg.gameSession, gameSession, 8);
	memcpy(jg.clientSession, sessions[seat], 8);
	AddComreg(&msg, ctJOINGAME, &jg, sizeof(jg));
	network.Send(static_cast<uint8_t>(seat), msg);
	// Have SendStatus tell everything again.
	memset(&lastStatus, 0, sizeof(lastStatus));
	for (base* obj : thegame.objects)
		obj->toldWait = -1;

	cout << "Player " << seat + 1 << " has " << (rejoin ? "re" : "") << "connected." << endl;
	if (seatsOpen)
		Broadcast("Player " + to_string(seat + 1) + " has connected. Welcome!");
	else
	{
		CatchUp(this, seat);
		Broadcast(PlayerName(seat) + " is back.");
	}
}

string server::PlayerName(int seat)
{
	color c = thegame.players[seat].c;
	return c != white ? ColorName(c) : "Player " + to_string(seat + 1);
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
			Broadcast(PlayerName(i) + " has disconnected." + (seatsOpen ? "" : " Their seat is kept for them."));
		}
	}
	// A game waits for a player who has left, but not once nobody is there.
	if (someoneLeft && empty())
	{
		cout << "Everyone has left." << endl;
		running = false;
	}
}

// Tells everyone how things stand, if that has changed since the last time.
void server::SendStatus()
{
	for (base* obj : thegame.objects)
	{
		int wait = (obj->moved ? 1 : obj->cooldown);
		if ("hexagon" == obj->_type || wait == obj->toldWait)
			continue;
		obj->toldWait = wait;
		PieceWait pw = { static_cast<uint8_t>(obj->i), static_cast<uint8_t>(obj->p), static_cast<uint8_t>(wait) };
		BroadcastComreg(ctWAIT, &pw, sizeof(pw));
	}

	GameStatus status = {};
	status.playerCount = static_cast<uint8_t>(MaxClients());
	status.turn = thegame.over ? NO_SEAT : static_cast<uint8_t>(thegame.turn - 1);
	status.over = thegame.over && !thegame.objects.empty();
	for (int i = 0; i < MaxClients(); ++i)
	{
		SeatStatus& seat = status.seats[i];
		seat.color = static_cast<uint8_t>(thegame.players[i].c);
		seat.connected = seated[i];
		seat.active = thegame.players[i].active;
	}
	if (0 == memcmp(&status, &lastStatus, sizeof(status)))
		return;
	lastStatus = status;
	BroadcastComreg(ctSTATUS, &status, sizeof(status));
}

void server::HandleChat(const string& text, unsigned int clientNum)
{
	if (text.empty())
		return;
	Broadcast(PlayerName(clientNum) + ": " + text);
}
