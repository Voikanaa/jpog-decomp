#include "game/ADebugMemUsage.h"

// The original leaves the memory as it was.
ADebugMemUsage::ADebugMemUsage(char*) : m_aUnused{}
{
}

ADebugMemUsage::~ADebugMemUsage() = default;

ADebugMemUsage& ADebugMemUsage::operator=(const ADebugMemUsage& other) = default;
