#pragma once

#include "common/abi.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/strings/TCStringPool.h"

// The commands of the keys and buttons, with their names and texts (SimJP.exe). A singleton, which only the static
// functions use.
class AGUICommands
{
public:
	enum eSimJPCommandEnum : int
	{
		COMMAND_NOT_FOUND = -1,
		COMMAND_NONE = 0,
#define JPOG_COMMAND_ENUM(number, name, fileName, text) COMMAND_##name = number,
#define JPOG_CONTEXT_BUTTON_COMMAND JPOG_COMMAND_ENUM
#define JPOG_DIRECT_INPUT_COMMAND JPOG_COMMAND_ENUM
#define JPOG_RANGER_HELICOPTER_COMMAND JPOG_COMMAND_ENUM
#define JPOG_ORDER_COMMAND JPOG_COMMAND_ENUM
#define JPOG_FOSSIL_HUNT_COMMAND JPOG_COMMAND_ENUM
#define JPOG_HEAD_OFFICE_COMMAND JPOG_COMMAND_ENUM
#define JPOG_CONSTRUCTION_COMMAND JPOG_COMMAND_ENUM
#define JPOG_CAMERA_COMMAND JPOG_COMMAND_ENUM
#include "game/AGUICommandList.inl"
#undef JPOG_COMMAND_ENUM
		COMMAND_CUSTOM = 0xA6, // a button with a text of its own
		COMMAND_COUNT
	};

	AGUICommands();
	AGUICommands(const AGUICommands&) = delete;
	AGUICommands& operator=(const AGUICommands&) = delete;
	~AGUICommands();

	// Empty for none.
	static Toshi::TLString TSTDCALL GetCommandString(eSimJPCommandEnum command);
	static Toshi::TPCString TSTDCALL GetCommandName(eSimJPCommandEnum command);
	static eSimJPCommandEnum TSTDCALL FindCommand(const Toshi::TPCString& name);

	// For the constructor.
	void MapContextButtons(Toshi::TCStringPool* strings);
	void MapDirectInput(Toshi::TCStringPool* strings);
	void MapRangerHelicopterModes(Toshi::TCStringPool* strings);
	void MapOrders(Toshi::TCStringPool* strings);
	void MapFossilHunt(Toshi::TCStringPool* strings);
	void MapHeadOffice(Toshi::TCStringPool* strings);
	void MapConstruction(Toshi::TCStringPool* strings);

protected:
	static AGUICommands* ms_pSingleton;

private:
	int m_aiTexts[COMMAND_COUNT] = {}; // of the locale
	Toshi::TPCString m_aNames[COMMAND_COUNT];
};
