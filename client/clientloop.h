#pragma once
#include <cstdint>
#include <string>

namespace client
{
// Opens the window and plays until the player leaves. With 0 for the address it asks for one. False if the client couldn't start; problem says why.
bool RunClient(uint32_t address, std::string& problem);
}
