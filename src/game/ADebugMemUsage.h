#pragma once

#include "common/layout.h"

// Would print how much memory a part of the program needs (SimJP.exe); the released game does nothing here.
class ADebugMemUsage
{
public:
	explicit ADebugMemUsage(char* name);
	ADebugMemUsage(const ADebugMemUsage&) = default;
	~ADebugMemUsage();

	ADebugMemUsage& operator=(const ADebugMemUsage& other);

private:
	unsigned char m_aUnused[0x148];
};
JPOG_ASSERT_SIZE(ADebugMemUsage, 0x148);
