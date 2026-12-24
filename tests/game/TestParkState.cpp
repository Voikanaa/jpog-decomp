#include "game/TestParkState.h"

#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TWString.h"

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

// A test's key for "Jump" is called "KEY Jump".
Toshi::TLString jpog::GetCommandKeyName(const Toshi::TPCString& command)
{
	Toshi::TWString name("KEY ");
	name += Toshi::TWString(*command);
	return Toshi::TSystem::GetLocale()->GetTemporary(name);
}

Toshi::TRandom& jpog::GetGameRandom()
{
	return test::g_oRandom;
}
