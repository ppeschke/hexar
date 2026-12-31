#include "NetworkClient.h"
#include "common.h"
#include <chrono>
#include <cstring>
using namespace std;

#define RETRY_MS 500
#define SEAT_RETRY_MS 3000	// after a ctSEATBUSY: the server's check of the other connection takes up to 3 s

namespace client
{

// Milliseconds, counted from no particular moment.
static uint64_t GetTicks()
{
	return chrono::duration_cast<chrono::milliseconds>(chrono::steady_clock::now().time_since_epoch()).count();
}

NetworkClient::NetworkClient(uint32_t address) : network(nCLIENT, address), retryAt(0), seated(false), ended(false)
{
	memset(gameSession, 0, sizeof(gameSession));
	memset(clientSession, 0, sizeof(clientSession));
	file.Load(gameSession, clientSession);
	sessionLock = CreateLockWrapper();
	connectThread = 0;
	stop = CreateEventWrapper();
	if (network.Startup())
		connectThread = StartThread(ConnectThreadProc, this);
	if (0 == connectThread)
	{
		why = "The network couldn't start.";
		ended = true;
	}
}

NetworkClient::~NetworkClient()
{
	SetEventWrapper(stop);
	network.SetAddress(0);	// interrupts a connection attempt
	if (connectThread)
	{
		WaitFor(connectThread, INFINITE);
		CloseThread(connectThread);
	}
	network.Shutdown();
	DestroyEventWrapper(stop);
	DestroyLockWrapper(sessionLock);
}

unsigned int __stdcall NetworkClient::ConnectThreadProc(void* param)
{
	static_cast<NetworkClient*>(param)->ConnectLoop();
	return 0;
}

void NetworkClient::ConnectLoop()
{
	do
	{
		if (!network.IsConnected(0) && GetTicks() >= retryAt)
		{
			seated = false;
			if (network.Connect())
				AskForSeat();
		}
	} while (!WaitFor(stop, RETRY_MS) && !ended);
}

void NetworkClient::AskForSeat()
{
	JoinGame jg = {};
	EnterLockWrapper(sessionLock);
	memcpy(jg.gameSession, gameSession, 8);
	memcpy(jg.clientSession, clientSession, 8);
	LeaveLockWrapper(sessionLock);

	const char noSession[8] = {};
	NetworkMessage msg;
	SetUpNetworkMessage(&msg, noSession, noSession);
	AddComreg(&msg, ctJOINGAME, &jg, sizeof(jg));
	network.Send(0, msg);
}

void NetworkClient::TakeSeat(const JoinGame& jg)
{
	EnterLockWrapper(sessionLock);
	memcpy(gameSession, jg.gameSession, 8);
	memcpy(clientSession, jg.clientSession, 8);
	LeaveLockWrapper(sessionLock);
	file.Save(jg.gameSession, jg.clientSession);
	seat = jg.playerNum;
	seated = true;
}

void NetworkClient::SetAddress(uint32_t address)
{
	network.SetAddress(address);	// interrupts a connection attempt
	network.Close(0);
	seated = false;
	retryAt = 0;
}

void NetworkClient::SendChat(const string& message)
{
	if (!message.empty())
		SendComreg(ctSTRING, message.data(), message.size());
}

void NetworkClient::SendComreg(ComregType type, const void* comreg, size_t size)
{
	if (!seated)
		return;
	const char noSession[8] = {};
	NetworkMessage msg;
	SetUpNetworkMessage(&msg, noSession, noSession);
	AddComreg(&msg, type, comreg, size);
	network.Send(0, msg);
}

bool NetworkClient::NextMessage(LinkEntry& message)
{
	NetworkMessage nm;
	while (network.GetNetworkMessage(nm))
	{
		if (nm.comregs.empty())
			continue;
		const LinkEntry& link = nm.comregs.front();
		switch (link.header.linkType)
		{
		case ctJOINGAME:
			if (const JoinGame* jg = link.As<JoinGame>())
				TakeSeat(*jg);
			break;
		case ctSEATBUSY:
			FileLog(lINFO, "Our seat still has a connection; trying again shortly.");
			retryAt = GetTicks() + SEAT_RETRY_MS;
			network.Close(0);
			break;
		case ctJOINREFUSED:
			why = link.AsString();
			ended = true;
			network.Close(0);
			break;
		default:
			message = link;
			return true;
		}
	}
	return false;
}
}
