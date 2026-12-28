#pragma once
#include <cstdint>
#include <list>
#include <string>
#include <vector>

// Raise this whenever the types or structs below change: both sides drop a connection with another version.
#define CURRENT_COMREG_VERSION 5

// When adding one, add its name to ComregTypeName too.
enum ComregType
{
	ctJOINGAME,		// client -> server: asks for a seat, or for its old one back (JoinGame)
					// server -> client: the seat it was given (JoinGame)
	ctJOINREFUSED,	// server -> a client it won't seat: the reason, as text
	ctSEATBUSY,		// server -> a client whose seat still has a connection; no payload. The client tries again
					// shortly, and the server meanwhile drops the other connection if it's dead.
	ctSTRING,		// client -> server: a line of chat
					// server -> client: a line to show, either chat or the server's own words

	// Before the game
	ctMENU,			// server -> everyone: all seats are taken, so pick a color; no payload
	ctCHOOSECOLOR,	// client -> server: the color it wants (ColorChoice)
	ctCOLORGRANTED,	// server -> the client that asked: the color is theirs (ColorChoice)
	ctCOLORTAKEN,	// server -> everyone, or a client that asked too late: the color is gone (ColorChoice)
	ctSETUP,		// server -> everyone: build the board (BoardSetup)
	ctPLAY,			// server -> everyone: the game begins, no payload

	// The game. A client asks with ctGRAB, ctBUY, ctMOVE or ctFIRE; if it's allowed, the server sends the same type to
	// everyone, and otherwise it tells the client why not with a ctSTRING.
	ctGRAB,			// both ways: a tile gets an owner (GrabTile)
	ctBUY,			// both ways: a new piece on a tile (BuyItem)
	ctMOVE,			// both ways: a piece goes to another tile, and any piece already there is beaten (MoveItem)
	ctFIRE,			// both ways: a turret destroys the piece on another tile (FireItem)
	ctSOLD,			// server -> everyone: a piece is gone, because its owner couldn't pay the upkeep (SoldItem)
	ctENDTURN,		// client -> server: no payload
	ctCREDITS,		// server -> client: how much money it has now (CreditsInfo)

	// Heartbeats, handled inside Network and never queued for the game: each side pings the other every
	// few seconds and answers a ping with a pong. A connection that stays silent too long is dropped.
	ctPING,			// both ways, no payload
	ctPONG			// both ways, no payload: the answer to a ping
};

// The longest chat line, in characters.
#define MAX_TEXT_LENGTH 255

// forward declare instead of including
// the entirety of Winsock (this is its own definition: 32 bits wide on x86, 64 on x64)
typedef uintptr_t SOCKET;
#define INVALID_SOCKET  (SOCKET)(~0)

// a NetworkMessage is a series of comregs
// that request or reply to one set of actions
//
// On the wire a message is:
//   NetworkHeader | LinkHeader * linksCount | comreg bytes, concatenated in link order

// BEGIN THINGS SENT ACROSS THE NETWORK
#pragma pack(push, 8)
struct NetworkHeader
{
	uint8_t		linksCount;
	uint32_t	finalLength;	// includes this NetworkHeader, the LinkHeaders and all comreg bytes
	uint8_t		version;
	char		game[8];		// Hexar leaves these two empty: JoinGame carries the sessions
	char		session[8];
};

struct LinkHeader
{
	uint16_t	length;
	uint8_t		linkType;
};

// From a client, only the sessions count: empty on a first join, or the ones it was given, to get its seat back.
struct JoinGame
{
	uint8_t playerNum;		// this client's seat, from 0
	uint8_t playerCount;	// seats in the game
	char gameSession[8];	// which game this is
	char clientSession[8];	// proves whose seat it is, so only that client is told
};

struct ColorChoice
{
	uint8_t color;			// red to cyan (see color.h)
};

struct BoardSetup
{
	uint8_t playerCount;
	uint8_t rings;			// how many tiles long each side of the board is
};

// Tiles are named by their row, i, and their position in it, p, both from 0.
struct GrabTile
{
	uint8_t i;
	uint8_t p;
	uint8_t color;			// the new owner's; the server ignores it from a client
};

enum ItemType : uint8_t
{
	itBASE,
	itTURRET,
	itWALKER
};

// The owner is whoever owns the tile.
struct BuyItem
{
	uint8_t item;			// ItemType
	uint8_t i;
	uint8_t p;
};

struct MoveItem
{
	uint8_t fromI;
	uint8_t fromP;
	uint8_t toI;
	uint8_t toP;
};

struct FireItem
{
	uint8_t fromI;
	uint8_t fromP;
	uint8_t toI;
	uint8_t toP;
};

struct SoldItem
{
	uint8_t i;
	uint8_t p;
};

struct CreditsInfo
{
	int32_t credits;
};
#pragma pack(pop)
// END THINGS SENT ACROSS THE NETWORK

// Each LinkEntry owns a copy of its comreg bytes, so a NetworkMessage
// can be copied, queued and dropped without any manual memory management.
struct LinkEntry
{
	LinkHeader			header = {};
	std::vector<char>	bytes;

	// Returns nullptr if the payload is too small to hold a T,
	// so a malformed message can't make us read past the buffer.
	template <typename T> const T* As() const
	{
		return bytes.size() >= sizeof(T) ? reinterpret_cast<const T*>(bytes.data()) : nullptr;
	}
	std::string AsString() const { return std::string(bytes.begin(), bytes.end()); }
};

struct NetworkMessage
{
	SOCKET					hSocket = INVALID_SOCKET;	// the socket this arrived on (receive side only)
	NetworkHeader			header = {};
	std::list<LinkEntry>	comregs;
};

void SetUpNetworkMessage(NetworkMessage* nm, const char* gameSession, const char* playerSession);
// Copies `size` bytes from `comreg`; the caller keeps ownership of its own memory.
void AddComreg(NetworkMessage* nm, uint8_t linkType, const void* comreg, size_t size);
void AddString(NetworkMessage* nm, const std::string& s);

// Serializes a message into its wire format (fills in linksCount and finalLength).
std::vector<char> FlattenMessage(const NetworkMessage& nm);

const char* ComregTypeName(uint8_t linkType);
