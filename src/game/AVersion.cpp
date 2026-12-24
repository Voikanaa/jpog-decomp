#include "game/AVersion.h"

unsigned int TSTDCALL AVersion::GetVersionNumber()
{
	return 0x140003;
}

const char* TSTDCALL AVersion::GetVersionString()
{
	return "v 24";
}
