#pragma once
#include <cstdarg>
#include <cstdint>
#include <string>

#define INFINITE 0xFFFFFFFF

// From the chattiest to the most serious: a level shows itself and everything after it.
// The names in logLevelNames (common.cpp) go in the same order.
enum LogLevel {
	lDEBUG,
	lVERBOSE,
	lINFO,
	lWARN,
	lERROR
};
const uint8_t MAX_PLAYERS = 6;
extern LogLevel g_logLevel;

void vConsoleLog(LogLevel level, const char* format, va_list args);
void vFileLog(LogLevel level, const char* format, va_list args);

void ConsoleLog(LogLevel level, const char* format, ...);
void FileLog(LogLevel level, const char* format, ...);
// Shown in every FileLog line after the time and process id: the client sets it to its sessions.
void SetLogTag(const char* tag);

uintptr_t CreateEventWrapper();
void SetEventWrapper(uintptr_t event);
void ResetEventWrapper(uintptr_t event);
void DestroyEventWrapper(uintptr_t event);

uintptr_t CreateLockWrapper();
bool TryEnterLockWrapper(uintptr_t lock);
void EnterLockWrapper(uintptr_t lock);
void LeaveLockWrapper(uintptr_t lock);
void DestroyLockWrapper(uintptr_t lock);

uintptr_t StartThread(unsigned int(__stdcall* threadfunction)(void*), void*);
void CloseThread(uintptr_t thread);	// once it has ended

bool WaitFor(uintptr_t handle, std::uint32_t milli);

// The whole file, ending in a 0; the caller delete[]s it. nullptr (and errno) if it can't be read.
char* ReadTextFile(const char* filename);

// Where to find a file from the assets folder: under the folder the game was started in, or else
// the program's own folder or one of those above it.
std::string AssetPath(const char* name);

void AbortGame();
// Waits up to `milli` ms for the global quit event; returns true if a quit was requested.
bool WaitForQuit(std::uint32_t milli);

std::uint8_t GetThreadCount(std::string name);

