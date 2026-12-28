#include "NetworkClient.h"
#include "common.h"
using namespace std;

#define RETRY_MS 500

namespace client
{

NetworkClient::NetworkClient(uint32_t address) : network(nCLIENT, address), seated(false), ended(false)
{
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
		if (!network.IsConnected(0) && network.Connect())
		{
			const char noSession[8] = {};
			NetworkMessage msg;
			SetUpNetworkMessage(&msg, noSession, noSession);
			AddComreg(&msg, ctJOINGAME, nullptr, 0);
			network.Send(0, msg);
		}
	} while (!WaitFor(stop, RETRY_MS) && !seated && !ended);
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
			seated = true;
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

bool NetworkClient::Ended()
{
	if (!ended && seated && !network.IsConnected(0))
	{
		why = "The connection to the server was lost.";
		ended = true;
	}
	return ended;
}
}
