#include "game/AGUICommands.h"

#include "toshi/kernel/TSystem.h"

using Toshi::TCStringPool;
using Toshi::TLString;
using Toshi::TPCString;
using Toshi::TSystem;

#define JPOG_MAP_COMMAND(number, name, fileName, text) \
	m_aiTexts[COMMAND_##name] = text; \
	m_aNames[COMMAND_##name] = strings->Get(fileName);

AGUICommands* AGUICommands::ms_pSingleton = nullptr;

AGUICommands::AGUICommands()
{
	ms_pSingleton = this;
	TCStringPool* strings = TSystem::GetCStringPool();
	MapContextButtons(strings);
	MapDirectInput(strings);
	MapRangerHelicopterModes(strings);
	MapOrders(strings);
	MapFossilHunt(strings);
	MapHeadOffice(strings);
	MapConstruction(strings);
#define JPOG_CAMERA_COMMAND JPOG_MAP_COMMAND
#include "game/AGUICommandList.inl"
}

AGUICommands::~AGUICommands()
{
	ms_pSingleton = nullptr;
}

TLString TSTDCALL AGUICommands::GetCommandString(eSimJPCommandEnum command)
{
	if (command == COMMAND_NONE || command == COMMAND_CUSTOM)
		return TLString();
	return TSystem::GetLocale()->Get(ms_pSingleton->m_aiTexts[command]);
}

TPCString TSTDCALL AGUICommands::GetCommandName(eSimJPCommandEnum command)
{
	return command == COMMAND_NOT_FOUND ? TPCString() : ms_pSingleton->m_aNames[command];
}

AGUICommands::eSimJPCommandEnum TSTDCALL AGUICommands::FindCommand(const TPCString& name)
{
	if (!name.IsEmpty())
		for (int command = 0; command < COMMAND_COUNT; ++command)
			if (ms_pSingleton->m_aNames[command] == name)
				return static_cast<eSimJPCommandEnum>(command);
	return COMMAND_NOT_FOUND;
}

void AGUICommands::MapContextButtons(TCStringPool* strings)
{
#define JPOG_CONTEXT_BUTTON_COMMAND JPOG_MAP_COMMAND
#include "game/AGUICommandList.inl"
}

void AGUICommands::MapDirectInput(TCStringPool* strings)
{
#define JPOG_DIRECT_INPUT_COMMAND JPOG_MAP_COMMAND
#include "game/AGUICommandList.inl"
}

void AGUICommands::MapRangerHelicopterModes(TCStringPool* strings)
{
#define JPOG_RANGER_HELICOPTER_COMMAND JPOG_MAP_COMMAND
#include "game/AGUICommandList.inl"
}

void AGUICommands::MapOrders(TCStringPool* strings)
{
#define JPOG_ORDER_COMMAND JPOG_MAP_COMMAND
#include "game/AGUICommandList.inl"
}

void AGUICommands::MapFossilHunt(TCStringPool* strings)
{
#define JPOG_FOSSIL_HUNT_COMMAND JPOG_MAP_COMMAND
#include "game/AGUICommandList.inl"
}

void AGUICommands::MapHeadOffice(TCStringPool* strings)
{
#define JPOG_HEAD_OFFICE_COMMAND JPOG_MAP_COMMAND
#include "game/AGUICommandList.inl"
}

void AGUICommands::MapConstruction(TCStringPool* strings)
{
#define JPOG_CONSTRUCTION_COMMAND JPOG_MAP_COMMAND
#include "game/AGUICommandList.inl"
}
