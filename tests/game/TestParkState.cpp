#include "game/TestParkState.h"

jpog::ParkSummary jpog::GetParkSummary()
{
	return test::g_oPark;
}

void jpog::SerialiseRootTask(ASaveData& data)
{
	test::g_fnRootTask(data);
}

void jpog::DeserialiseRootTask(ASaveData& data)
{
	test::g_fnRootTask(data);
}

Toshi::TRandom& jpog::GetGameRandom()
{
	return test::g_oRandom;
}
