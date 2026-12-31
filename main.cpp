#include <cstdio>
#include <cstring>
#include <string>
#include "Network.h"
#include "common.h"
#include "client/clientloop.h"
#include "server/serverloop.h"
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

struct Args
{
	bool server = false;
	bool client = false;
	int seats = 1;
	uint32_t ip = 0;	// 0 when there's no --ip: the client asks for one, unless the server is right here
};

Args g_args;
LogLevel g_logLevel = lINFO;	// --log-level changes it
uintptr_t g_hQuitEvent = CreateEventWrapper();	// set by AbortGame

// --help. Keep it in step with ParseArguments.
static void PrintHelp()
{
	printf(
		"Hexar\n"
		"\n"
		"Starts as a client, unless --server is given. Give both to host a game and play in it.\n"
		"\n"
		"Options (--name VALUE and --name=VALUE both work):\n"
		"  --server             Host a game, on TCP port %u.\n"
		"  --client             Play. This is the default, so it's needed only along with --server.\n"
		"  --seats N            Players in the game the server hosts, 1 to %u (default 1).\n"
		"  --ip A.B.C.D         The server to connect to. Without it the game asks\n"
		"                       for one, or with --server it plays on this computer's server.\n"
		"  --log-level LEVEL    debug, verbose, info, warning or error (default info).\n"
		"  --help, -h           Show this.\n"
		"\n"
		"Example: Hexar.exe --server --client --seats 2\n",
		HEXAR_PORT, MAX_PLAYERS);
}

// Matches "--name VALUE" and "--name=VALUE". True if argv[i] is this option; value is nullptr if it's missing.
static bool Option(const char* name, int argc, char* argv[], int& i, const char*& value)
{
	size_t length = strlen(name);
	if (0 != strncmp(argv[i], name, length))
		return false;
	if ('=' == argv[i][length])
		value = &argv[i][length + 1];
	else if ('\0' == argv[i][length])
		value = (i + 1 < argc && 0 != strncmp(argv[i + 1], "--", 2)) ? argv[++i] : nullptr;
	else
		return false;
	if (nullptr != value && '\0' == *value)
		value = nullptr;
	return true;
}

static bool SetLogLevel(const std::string& name)
{
	static const char* const names[] = { "debug", "verbose", "info", "warning", "error" };	// LogLevel's order
	for (int i = 0; i < 5; ++i)
	{
		if (name == names[i])
		{
			g_logLevel = static_cast<LogLevel>(i);
			return true;
		}
	}
	return false;
}

// False if something's wrong; problem says what.
static bool ParseArguments(int argc, char* argv[], std::string& problem)
{
	for (int i = 1; i < argc; ++i)
	{
		const std::string option = argv[i];
		const char* value = nullptr;
		if ("--server" == option)
			g_args.server = true;
		else if ("--client" == option)
			g_args.client = true;
		else if (Option("--seats", argc, argv, i, value))
		{
			if (nullptr == value || 1 != strlen(value) || value[0] < '1' || value[0] > '0' + MAX_PLAYERS)
			{
				problem = "--seats needs a number from 1 to " + std::to_string(MAX_PLAYERS) + ".";
				return false;
			}
			g_args.seats = value[0] - '0';
		}
		else if (Option("--ip", argc, argv, i, value))
		{
			if (nullptr == value || !ParseIP(value, g_args.ip))
			{
				problem = "--ip needs an address like 192.168.1.20.";
				return false;
			}
		}
		else if (Option("--log-level", argc, argv, i, value))
		{
			if (nullptr == value || !SetLogLevel(value))
			{
				problem = "--log-level needs one of: debug verbose info warning error.";
				return false;
			}
		}
		else
		{
			problem = "There's no option called " + option + ".";
			return false;
		}
	}
	if (!g_args.server)
		g_args.client = true;
	else if (0 == g_args.ip)
		g_args.ip = 0x7F000001;	// 127.0.0.1: we're hosting, so our own server
	return true;
}

static unsigned int __stdcall ServerThreadProc(void*)
{
	RunServer(g_args.seats);
	return 0;
}

int main(int argc, char* argv[])
{
	for (int i = 1; i < argc; ++i)
	{
		if (0 == strcmp(argv[i], "--help") || 0 == strcmp(argv[i], "-h"))
		{
			PrintHelp();
			return 0;
		}
	}
	// The server's log goes to stdout. Unbuffered, so it's complete even if the program is killed.
	setvbuf(stdout, nullptr, _IONBF, 0);

	std::string problem;
	if (!ParseArguments(argc, argv, problem))
	{
		printf("%s\nRun with --help to see the options.\n", problem.c_str());
		return 1;
	}

	if (!g_args.client)
		return RunServer(g_args.seats) ? 0 : 1;

	uintptr_t serverThread = 0;
	if (g_args.server)
	{
		serverThread = StartThread(ServerThreadProc, nullptr);
		if (0 == serverThread)
		{
			printf("Could not start the server thread.\n");
			return 1;
		}
	}
	else
	{
		// Just a client: let go of the console. One that was opened for us closes; a terminal we were
		// started from stays as it was.
		FreeConsole();
	}

	bool ok = client::RunClient(g_args.ip, problem);
	if (!ok)
	{
		FileLog(lERROR, "The client couldn't start: %s", problem.c_str());
		MessageBoxA(nullptr, problem.c_str(), "Hexar couldn't start", MB_OK | MB_ICONERROR);
	}

	// Leaving the game also ends a server running alongside it.
	AbortGame();
	if (serverThread)
	{
		WaitFor(serverThread, INFINITE);
		CloseThread(serverThread);
	}
	return ok ? 0 : 1;
}
