#pragma once

namespace client
{

// Remembers which seat we had, so a client that was closed (or crashed) can get it back when it's started again.
// The file is HexarSession1.txt in the folder the game was started in. A client keeps its file to itself while
// it runs, so a second one started from the same folder uses HexarSession2.txt, and so on.
// Without a file (a read-only folder, say) the seat is only remembered until the client closes.
class SessionFile
{
public:
	SessionFile();
	~SessionFile();
	SessionFile(const SessionFile&) = delete;
	SessionFile& operator=(const SessionFile&) = delete;

	// Both are 8 letters or digits, as the server gave them. False, leaving them alone, if there are none.
	bool Load(char* gameSession, char* clientSession);
	void Save(const char* gameSession, const char* clientSession);

private:
	int file;	// -1 if there isn't one
};
}
