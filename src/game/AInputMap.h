#pragma once

#include "common/abi.h"
#include "game/AGUICommands.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/input/TInputInterface.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TMap.h"

#include <vector>

class AOptionLoadEvent;
class AOptions;

namespace jpog
{

// A button or an axis of a device.
struct InputName
{
	int iDoodad;
	Toshi::TLString sLabel; // for the player
	Toshi::TPCString sName; // in files
};

} // namespace jpog

// Which keys and buttons ("doodads") give which commands (SimJP.exe): from Data/GUI/Controls.ini, then as the player
// wants them, from the options. A command can have several keys, and a key several commands. A singleton.
class AInputMap : public Toshi::TObject
{
public:
	using Commands = Toshi::TMap<int, AGUICommands::eSimJPCommandEnum, Toshi::TComparator<int>>;
	using Doodads =
	    Toshi::TMap<AGUICommands::eSimJPCommandEnum, int, Toshi::TComparator<AGUICommands::eSimJPCommandEnum>>;

	// Our names, after those in the options file. FP is the first person's view.
	enum Flag : int
	{
		FLAG_NONE = -1,
		FLAG_INVERT_MOUSE_FP,
		FLAG_EDGE_SCROLL,
		FLAG_COUNT
	};
	enum Property : int
	{
		PROPERTY_NONE = -1,
		PROPERTY_MOUSE_SENSITIVITY_FP,
		PROPERTY_STICK_SENSITIVITY_FP,
		PROPERTY_COUNT
	};

	AInputMap();
	AInputMap(const AInputMap&) = delete;
	AInputMap& operator=(const AInputMap&) = delete;
	~AInputMap() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;
	static AInputMap* TSTDCALL GetInputMap();

	// Adds the keys of a file to `commands`; false if it can't be read. Those of the map itself also become the keys
	// that move the cursor.
	bool Load(const char* file, Commands& commands);
	// The group "Controls" of the options. What it has for a command replaces all of the command's keys.
	bool SerialiseOptions(AOptions& options);
	bool DeserialiseOptions(AOptions& options);

	bool IsInput(int doodad, AGUICommands::eSimJPCommandEnum command);
	// The event type isn't used.
	void AddInputMapping(AGUICommands::eSimJPCommandEnum command, int doodad,
	                     Toshi::TInputInterface::EventType eventType);
	void ClearInputMapping(AGUICommands::eSimJPCommandEnum command);
	void ClearInputMapping(int doodad);
	// All commands of a key, and all keys of a command: start with FindInputMapping, and go on until there is
	// COMMAND_NOT_FOUND or 0.
	Commands::Iterator FindInputMapping(int doodad);
	Doodads::Iterator FindInputMapping(AGUICommands::eSimJPCommandEnum command);
	AGUICommands::eSimJPCommandEnum GetNextInputMapping(int doodad, Commands::Iterator& position);
	int GetNextInputMapping(AGUICommands::eSimJPCommandEnum command, Doodads::Iterator& position);

	// The key to show for a command, or 0: of the mouse, else the last one of the keyboard, else of a controller.
	int FindDoodad(AGUICommands::eSimJPCommandEnum command);
	int FindDisplayDoodad(AGUICommands::eSimJPCommandEnum command); // from Data/GUI/ControlsDisplay.ini
	Toshi::TLString GetMappedName(AGUICommands::eSimJPCommandEnum command);

	void AddInputName(int doodad, int text, const char* name);
	int FindDoodad(const Toshi::TPCString& name); // -1 if there is none
	Toshi::TLString GetDoodadLabel(int doodad);
	Toshi::TPCString GetDoodadName(int doodad);

	bool IsFlagSet(Flag flag) const;
	unsigned int GetFlags() const;
	void SetFlag(Flag flag);
	void ClearFlag(Flag flag);
	Flag FindFlag(const Toshi::TPCString& name) const;
	Toshi::TPCString GetFlagName(Flag flag) const;
	const PPropertyValue& GetProperty(Property property) const;
	void SetProperty(Property property, const PPropertyValue& value);
	Property FindProperty(const Toshi::TPCString& name) const;
	Toshi::TPCString GetPropertyName(Property property) const;

protected:
	static AInputMap* ms_pSingleton;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static bool TSTDCALL OnOptionLoad(AInputMap* map, AOptions* options, AOptionLoadEvent* event);

	Commands m_oCommands = Commands(10);
	Doodads m_oDoodads = Doodads(10);           // the same, the other way round
	Commands m_oDisplayCommands = Commands(10); // the keys that the player is told about
	std::vector<jpog::InputName> m_aNames;
	Toshi::TListener<AInputMap, AOptions, AOptionLoadEvent> m_oOptionListener;
	unsigned int m_uiFlags;
	PPropertyValue m_aProperties[PROPERTY_COUNT];
	Toshi::TPCString m_aFlagNames[FLAG_COUNT];
	Toshi::TPCString m_aPropertyNames[PROPERTY_COUNT];
};
