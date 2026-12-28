#include "SessionFile.h"
#include "common.h"
#include <cctype>
#include <cstring>
#include <string>
#include <fcntl.h>
#include <io.h>
#include <share.h>
#include <sys/stat.h>
using namespace std;

namespace client
{

SessionFile::SessionFile() : file(-1)
{
	for (int i = 1; i <= MAX_PLAYERS && file < 0; ++i)
	{
		string name = "HexarSession" + to_string(i) + ".txt";
		// Nobody else can open it until we close it, or Windows does because we crashed.
		if (0 != _sopen_s(&file, name.c_str(), _O_RDWR | _O_CREAT | _O_BINARY, _SH_DENYRW, _S_IREAD | _S_IWRITE))
			file = -1;
		else
			FileLog(lINFO, "Keeping our session in %s.", name.c_str());
	}
	if (file < 0)
		FileLog(lWARN, "Couldn't open a session file; a restart won't get our seat back.");
}

SessionFile::~SessionFile()
{
	if (file >= 0)
		_close(file);
}

bool SessionFile::Load(char* gameSession, char* clientSession)
{
	char text[16];
	if (file < 0 || _lseek(file, 0, SEEK_SET) < 0 || sizeof(text) != _read(file, text, sizeof(text)))
		return false;
	for (char c : text)
	{
		if (!isalnum(static_cast<unsigned char>(c)))
			return false;
	}
	memcpy(gameSession, text, 8);
	memcpy(clientSession, text + 8, 8);
	return true;
}

void SessionFile::Save(const char* gameSession, const char* clientSession)
{
	char text[16];
	memcpy(text, gameSession, 8);
	memcpy(text + 8, clientSession, 8);
	if (file >= 0 && (_lseek(file, 0, SEEK_SET) < 0 || sizeof(text) != _write(file, text, sizeof(text))))
		FileLog(lWARN, "Couldn't save our session; a restart won't get our seat back.");
}
}
