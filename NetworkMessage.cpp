#include "NetworkMessage.h"
#include "common.h"
#include <cstring>
using namespace std;

void SetUpNetworkMessage(NetworkMessage* nm, const char* gameSession, const char* playerSession)
{
    nm->hSocket = INVALID_SOCKET;
    nm->comregs.clear();
    nm->header = {};
    nm->header.version = CURRENT_COMREG_VERSION;
    memcpy(nm->header.game, gameSession, 8);
    memcpy(nm->header.session, playerSession, 8);
}

void AddComreg(NetworkMessage* nm, uint8_t linkType, const void* comreg, size_t size)
{
    if (nm->comregs.size() >= UINT8_MAX)
    {
        ConsoleLog(lERROR, "AddComreg: message already has %u links; dropping %s.", UINT8_MAX, ComregTypeName(linkType));
        return;
    }
    if (size > UINT16_MAX)
    {
        ConsoleLog(lERROR, "AddComreg: %s is too large (%zu bytes).", ComregTypeName(linkType), size);
        return;
    }

    LinkEntry le;
    le.header.length = static_cast<uint16_t>(size);
    le.header.linkType = linkType;
    if (size > 0)
    {
        const char* src = static_cast<const char*>(comreg);
        le.bytes.assign(src, src + size);
    }
    nm->comregs.push_back(std::move(le));
    nm->header.linksCount = static_cast<uint8_t>(nm->comregs.size());
}

void AddString(NetworkMessage* nm, const string& s)
{
    AddComreg(nm, ctSTRING, s.data(), s.size());
}

vector<char> FlattenMessage(const NetworkMessage& nm)
{
    NetworkHeader header = nm.header;
    size_t dataLength = 0;
    for (const LinkEntry& e : nm.comregs)
        dataLength += e.bytes.size();

    header.linksCount = static_cast<uint8_t>(nm.comregs.size());
    header.finalLength = static_cast<uint32_t>(sizeof(NetworkHeader) + sizeof(LinkHeader) * nm.comregs.size() + dataLength);

    vector<char> out;
    out.reserve(header.finalLength);
    const char* h = reinterpret_cast<const char*>(&header);
    out.insert(out.end(), h, h + sizeof(NetworkHeader));
    for (const LinkEntry& e : nm.comregs)
    {
        LinkHeader lh = e.header;
        lh.length = static_cast<uint16_t>(e.bytes.size());
        const char* l = reinterpret_cast<const char*>(&lh);
        out.insert(out.end(), l, l + sizeof(LinkHeader));
    }
    for (const LinkEntry& e : nm.comregs)
        out.insert(out.end(), e.bytes.begin(), e.bytes.end());
    return out;
}

const char* ComregTypeName(uint8_t linkType)
{
    // in the same order as ComregType
    static const char* names[] = {
        "JoinGame", "JoinRefused", "SeatBusy", "String", "Notice",
        "Menu", "ChooseColor", "ColorGranted", "Status", "Setup", "Play",
        "Grab", "Buy", "Move", "Fire", "Sell", "Wait", "EndTurn", "Credits",
        "Ping", "Pong"
    };
    static_assert(sizeof(names) / sizeof(names[0]) == ctPONG + 1, "every ComregType needs a name");
    if (linkType < sizeof(names) / sizeof(names[0]))
        return names[linkType];
    return "Unknown";
}

