#include "game/AInputMap.h"

#include "game/AOptions.h"
#include "game/Keyboard.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyReader.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TLString;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;

JPOG_DEFINE_CLASS(AInputMap, TObject)

AInputMap* AInputMap::ms_pSingleton = nullptr;

namespace
{

constexpr int NO_DOODAD = 0;
constexpr int DOODAD_NOT_FOUND = -1;

// The first and last doodads of the devices.
constexpr int FIRST_CONTROLLER_DOODAD = 0x10000;
constexpr int LAST_CONTROLLER_DOODAD = 0x1001C;
constexpr int FIRST_KEY = 0x20000;
constexpr int LAST_KEY = 0x20080;

// One of these stands for the left and right key; it is called as the left one.
constexpr int KEY_ANY_SHIFT = 0x20002;
constexpr int KEY_ANY_CONTROL = 0x20003;
constexpr int KEY_ANY_ALT = 0x20004;
constexpr int KEY_LEFT_SHIFT = 0x2002E;
constexpr int KEY_LEFT_CONTROL = 0x20021;
constexpr int KEY_LEFT_ALT = 0x2003C;

struct InputNameInfo
{
	int iDoodad;
	int iText;
	const char* szName;
};
constexpr InputNameInfo INPUT_NAMES[] = {
    {0x30001, 0x4C7C, "BUTTON_1"},
    {0x30002, 0x4C7D, "BUTTON_2"},
    {0x30003, 0x4C7E, "BUTTON_3"},
    {0x30004, 0x4C7F, "BUTTON_4"},
    {0x30005, 0x4C80, "BUTTON_5"},
    {0x30006, 0x4C81, "BUTTON_6"},
    {0x30007, 0x4C82, "BUTTON_7"},
    {0x30008, 0x4C83, "BUTTON_8"},
    {0x30009, 0x4C84, "BUTTON_WHEEL_FORWARD"},
    {0x3000A, 0x4C85, "BUTTON_WHEEL_BACKWARD"},
    {0x3000B, 0x4C86, "AXIS_CURSOR"},
    {0x3000C, 0x4C87, "AXIS_WHEEL"},
    {0x20001, 0x4C00, "VIRTSTK_DIRECTIONAL"},
    {0x20002, 0x4C2A, "VIRTKEY_SHIFT"},
    {0x20003, 0x4C1D, "VIRTKEY_CONTROL"},
    {0x20004, 0x4C38, "VIRTKEY_ALT"},
    {0x20005, 0x4C01, "KEY_ESCAPE"},
    {0x20006, 0x4C02, "KEY_1"},
    {0x20007, 0x4C03, "KEY_2"},
    {0x20008, 0x4C04, "KEY_3"},
    {0x20009, 0x4C05, "KEY_4"},
    {0x2000A, 0x4C06, "KEY_5"},
    {0x2000B, 0x4C07, "KEY_6"},
    {0x2000C, 0x4C08, "KEY_7"},
    {0x2000D, 0x4C09, "KEY_8"},
    {0x2000E, 0x4C0A, "KEY_9"},
    {0x2000F, 0x4C0B, "KEY_0"},
    {0x20010, 0x4C0C, "KEY_MINUS"},
    {0x20011, 0x4C0D, "KEY_EQUALS"},
    {0x20012, 0x4C0E, "KEY_BACK"},
    {0x20013, 0x4C0F, "KEY_TAB"},
    {0x20014, 0x4C10, "KEY_Q"},
    {0x20015, 0x4C11, "KEY_W"},
    {0x20016, 0x4C12, "KEY_E"},
    {0x20017, 0x4C13, "KEY_R"},
    {0x20018, 0x4C14, "KEY_T"},
    {0x20019, 0x4C15, "KEY_Y"},
    {0x2001A, 0x4C16, "KEY_U"},
    {0x2001B, 0x4C17, "KEY_I"},
    {0x2001C, 0x4C18, "KEY_O"},
    {0x2001D, 0x4C19, "KEY_P"},
    {0x2001E, 0x4C1A, "KEY_LBRACKET"},
    {0x2001F, 0x4C1B, "KEY_RBRACKET"},
    {0x20020, 0x4C1C, "KEY_RETURN"},
    {0x20022, 0x4C1E, "KEY_A"},
    {0x20023, 0x4C1F, "KEY_S"},
    {0x20024, 0x4C20, "KEY_D"},
    {0x20025, 0x4C21, "KEY_F"},
    {0x20026, 0x4C22, "KEY_G"},
    {0x20027, 0x4C23, "KEY_H"},
    {0x20028, 0x4C24, "KEY_J"},
    {0x20029, 0x4C25, "KEY_K"},
    {0x2002A, 0x4C26, "KEY_L"},
    {0x2002B, 0x4C27, "KEY_SEMICOLON"},
    {0x2002C, 0x4C28, "KEY_APOSTROPHE"},
    {0x2002D, 0x4C29, "KEY_GRAVE"},
    {0x2002F, 0x4C2B, "KEY_BACKSLASH"},
    {0x20030, 0x4C2C, "KEY_Z"},
    {0x20031, 0x4C2D, "KEY_X"},
    {0x20032, 0x4C2E, "KEY_C"},
    {0x20033, 0x4C2F, "KEY_V"},
    {0x20034, 0x4C30, "KEY_B"},
    {0x20035, 0x4C31, "KEY_N"},
    {0x20036, 0x4C32, "KEY_M"},
    {0x20037, 0x4C33, "KEY_COMMA"},
    {0x20038, 0x4C34, "KEY_PERIOD"},
    {0x20039, 0x4C35, "KEY_SLASH"},
    {0x2003B, 0x4C37, "KEY_MULTIPLY"},
    {0x2003D, 0x4C39, "KEY_SPACE"},
    {0x2003E, 0x4C3A, "KEY_CAPITAL"},
    {0x2003F, 0x4C3B, "KEY_F1"},
    {0x20040, 0x4C3C, "KEY_F2"},
    {0x20041, 0x4C3D, "KEY_F3"},
    {0x20042, 0x4C3E, "KEY_F4"},
    {0x20043, 0x4C3F, "KEY_F5"},
    {0x20044, 0x4C40, "KEY_F6"},
    {0x20045, 0x4C41, "KEY_F7"},
    {0x20046, 0x4C42, "KEY_F8"},
    {0x20047, 0x4C43, "KEY_F9"},
    {0x20048, 0x4C44, "KEY_F10"},
    {0x20049, 0x4C45, "KEY_NUMLOCK"},
    {0x2004A, 0x4C46, "KEY_SCROLL"},
    {0x2004B, 0x4C47, "KEY_NUMPAD7"},
    {0x2004C, 0x4C48, "KEY_NUMPAD8"},
    {0x2004D, 0x4C49, "KEY_NUMPAD9"},
    {0x2004E, 0x4C4A, "KEY_SUBTRACT"},
    {0x2004F, 0x4C4B, "KEY_NUMPAD4"},
    {0x20050, 0x4C4C, "KEY_NUMPAD5"},
    {0x20051, 0x4C4D, "KEY_NUMPAD6"},
    {0x20052, 0x4C4E, "KEY_ADD"},
    {0x20053, 0x4C4F, "KEY_NUMPAD1"},
    {0x20054, 0x4C50, "KEY_NUMPAD2"},
    {0x20055, 0x4C51, "KEY_NUMPAD3"},
    {0x20056, 0x4C52, "KEY_NUMPAD0"},
    {0x20057, 0x4C53, "KEY_DECIMAL"},
    {0x20058, 0x4C54, "KEY_F11"},
    {0x20059, 0x4C55, "KEY_F12"},
    {0x2005A, 0x4C56, "KEY_F13"},
    {0x2005B, 0x4C57, "KEY_F14"},
    {0x2005C, 0x4C58, "KEY_F15"},
    {0x2005D, 0x4C59, "KEY_KANA"},
    {0x2005E, 0x4C5A, "KEY_CONVERT"},
    {0x2005F, 0x4C5B, "KEY_NOCONVERT"},
    {0x20060, 0x4C5C, "KEY_YEN"},
    {0x20061, 0x4C5D, "KEY_NUMPADEQUALS"},
    {0x20062, 0x4C5E, "KEY_CIRCUMFLEX"},
    {0x20063, 0x4C5F, "KEY_AT"},
    {0x20064, 0x4C60, "KEY_COLON"},
    {0x20065, 0x4C61, "KEY_UNDERLINE"},
    {0x20066, 0x4C62, "KEY_KANJI"},
    {0x20067, 0x4C63, "KEY_STOP"},
    {0x20068, 0x4C64, "KEY_AX"},
    {0x20069, 0x4C65, "KEY_UNLABELED"},
    {0x2006A, 0x4C66, "KEY_NUMPADENTER"},
    {0x2006C, 0x4C68, "KEY_NUMPADCOMMA"},
    {0x2006D, 0x4C69, "KEY_DIVIDE"},
    {0x2006E, 0x4C6A, "KEY_SYSRQ"},
    {0x20071, 0x4C6C, "KEY_PAUSE"},
    {0x20070, 0x4C6D, "KEY_HOME"},
    {0x20072, 0x4C6E, "KEY_UP"},
    {0x20073, 0x4C6F, "KEY_PRIOR"},
    {0x20074, 0x4C70, "KEY_LEFT"},
    {0x20075, 0x4C71, "KEY_RIGHT"},
    {0x20076, 0x4C72, "KEY_END"},
    {0x20077, 0x4C73, "KEY_DOWN"},
    {0x20078, 0x4C74, "KEY_NEXT"},
    {0x20079, 0x4C75, "KEY_INSERT"},
    {0x2007A, 0x4C76, "KEY_DELETE"},
    {0x2007B, 0x4C77, "KEY_LWIN"},
    {0x2007C, 0x4C78, "KEY_RWIN"},
    {0x2007D, 0x4C79, "KEY_APPS"},
    {0x2007E, 0x4C7A, "KEY_POWER"},
    {0x2007F, 0x4C7B, "KEY_SLEEP"},
};

// Collects the keys that move the cursor: the first and the second one for each direction.
class CursorKeys
{
public:
	void Add(AGUICommands::eSimJPCommandEnum command, int doodad)
	{
		if (command < AGUICommands::COMMAND_UP || command > AGUICommands::COMMAND_RIGHT)
			return;
		for (auto& keys : m_aaiKeys)
		{
			int& key = keys[command - AGUICommands::COMMAND_UP];
			if (key == NO_DOODAD)
			{
				key = doodad;
				return;
			}
		}
	}
	void Use() const
	{
		for (int set = 0; set < NUM_SETS; ++set)
			jpog::SetCursorKeys(set, m_aaiKeys[set][0], m_aaiKeys[set][1], m_aaiKeys[set][2], m_aaiKeys[set][3]);
	}

private:
	static constexpr int NUM_SETS = 2;
	int m_aaiKeys[NUM_SETS][4] = {}; // up, down, left, right
};

template <class Map, class Value> void RemoveValue(Map& map, const Value& value)
{
	for (int i = map.Count() - 1; i >= 0; --i)
		if (map[i].second == value)
			map.RemoveAt(i);
}

template <class Map, class Key> void RemoveKey(Map& map, const Key& key)
{
	for (int i = map.FindFirst(key); i != -1; i = map.FindFirst(key))
		map.RemoveAt(i);
}

const jpog::InputName* FindName(const std::vector<jpog::InputName>& names, int doodad)
{
	const auto name =
	    std::find_if(names.begin(), names.end(), [&](const jpog::InputName& other) { return other.iDoodad == doodad; });
	return name == names.end() ? nullptr : &*name;
}

} // namespace

AInputMap::AInputMap() : m_uiFlags(0)
{
	ms_pSingleton = this;
	SetFlag(FLAG_EDGE_SCROLL);
	m_oOptionListener.Connect(AOptions::GetOptions()->GetOptionLoadEmitter(), this, OnOptionLoad, 0);

	Toshi::TCStringPool& strings = *TSystem::GetCStringPool();
	m_aFlagNames[FLAG_INVERT_MOUSE_FP] = strings.Get("InvertMouseFP");
	m_aFlagNames[FLAG_EDGE_SCROLL] = strings.Get("EdgeScroll");
	m_aPropertyNames[PROPERTY_MOUSE_SENSITIVITY_FP] = strings.Get("MouseSensitivityFP");
	m_aPropertyNames[PROPERTY_STICK_SENSITIVITY_FP] = strings.Get("StickSensitivityFP");
	for (PPropertyValue& value : m_aProperties)
		value = 1.0f;

	for (const InputNameInfo& info : INPUT_NAMES)
		AddInputName(info.iDoodad, info.iText, info.szName);
	// Windows knows what is written on the player's keyboard.
	for (jpog::InputName& name : m_aNames)
	{
		if (name.iDoodad < FIRST_KEY || name.iDoodad >= LAST_KEY)
			continue;
		int key = name.iDoodad;
		if (key == KEY_ANY_SHIFT)
			key = KEY_LEFT_SHIFT;
		else if (key == KEY_ANY_CONTROL)
			key = KEY_LEFT_CONTROL;
		else if (key == KEY_ANY_ALT)
			key = KEY_LEFT_ALT;
		const TLString label = jpog::GetLocalisedKeyName(key);
		if (!label->IsEmpty())
			name.sLabel = label;
	}

	Load("Data/GUI/Controls.ini", m_oCommands);
	Load("Data/GUI/ControlsDisplay.ini", m_oDisplayCommands);
}

AInputMap::~AInputMap()
{
	ms_pSingleton = nullptr;
}

AInputMap* TSTDCALL AInputMap::GetInputMap()
{
	return ms_pSingleton;
}

// Files and options

bool AInputMap::Load(const char* file, Commands& commands)
{
	PPropertyReader reader;
	PProperties properties;
	if (!reader.Load(Toshi::TCString(file), properties))
		return false;
	CursorKeys cursorKeys;
	for (auto it = properties.Begin(); it != properties.End(); ++it)
	{
		if (!it->GetName().GetSubName().IsEmpty() || it->GetValue()->GetType() != PPropertyValue::TYPE_TPCSTRING)
			continue;
		const AGUICommands::eSimJPCommandEnum command = AGUICommands::FindCommand(it->GetName().GetString());
		const int doodad = FindDoodad(it->GetValue()->GetTPCString());
		if (command == AGUICommands::COMMAND_NOT_FOUND || doodad == DOODAD_NOT_FOUND)
			continue;
		cursorKeys.Add(command, doodad);
		commands.Insert(doodad, command);
		if (&commands == &m_oCommands)
			m_oDoodads.Insert(command, doodad);
	}
	if (&commands == &m_oCommands)
		cursorKeys.Use();
	return true;
}

bool AInputMap::SerialiseOptions(AOptions& options)
{
	if (!options.PutGroup("Controls"))
		return true;
	for (int i = 0; i < FLAG_COUNT; ++i)
		options.PutOption(m_aFlagNames[i]->GetString(0), IsFlagSet(static_cast<Flag>(i)));
	for (int i = 0; i < PROPERTY_COUNT; ++i)
		options.PutOption(m_aPropertyNames[i]->GetString(0), m_aProperties[i]);
	PPropertyValue value;
	for (int i = 0; i < m_oDoodads.Count(); ++i)
	{
		const AGUICommands::eSimJPCommandEnum command = m_oDoodads[i].first;
		if (i == 0 || command != m_oDoodads[i - 1].first)
		{
			value = new PPropertyValueArray(2);
			// The options share the array, which gets the keys now.
			options.PutOption(AGUICommands::GetCommandName(command)->GetString(0), value);
		}
		value.GetArray()->GetValues().Push(PPropertyValue(GetDoodadName(m_oDoodads[i].second)));
	}
	options.CloseGroup();
	return true;
}

bool AInputMap::DeserialiseOptions(AOptions& options)
{
	if (!options.GetGroup("Controls"))
		return true;
	for (int i = 0; i < FLAG_COUNT; ++i)
	{
		bool isSet;
		if (!options.GetOption(m_aFlagNames[i]->GetString(0), isSet))
			continue;
		if (isSet)
			SetFlag(static_cast<Flag>(i));
		else
			ClearFlag(static_cast<Flag>(i));
	}
	for (int i = 0; i < PROPERTY_COUNT; ++i)
	{
		PPropertyValue value;
		if (options.GetOption(m_aPropertyNames[i]->GetString(0), value))
			m_aProperties[i] = value;
	}

	// As in the original, the cursor has no keys afterwards if the options have none for it.
	CursorKeys cursorKeys;
	const PProperties& properties = *options.GetCurrentProperties();
	for (auto it = properties.Begin(); it != properties.End(); ++it)
	{
		if (it->GetValue()->GetType() != PPropertyValue::TYPE_ARRAY)
			continue;
		const AGUICommands::eSimJPCommandEnum command = AGUICommands::FindCommand(it->GetName().GetName());
		if (command == AGUICommands::COMMAND_NOT_FOUND)
			continue;
		ClearInputMapping(command);
		const auto& keys = it->GetValue()->GetArray()->GetValues();
		for (int i = 0; i < keys.GetNumElements(); ++i)
		{
			// Quirk `input-unknown-key`: compares with 0, so an unknown name gives the command the doodad -1.
			const int doodad = FindDoodad(keys[i].GetTPCString());
			if (doodad == 0)
				continue;
			AddInputMapping(command, doodad, Toshi::TInputInterface::EVENT_BUTTON_DOWN);
			cursorKeys.Add(command, doodad);
		}
	}
	cursorKeys.Use();
	options.CloseGroup();
	return true;
}

bool TSTDCALL AInputMap::OnOptionLoad(AInputMap* map, AOptions* options, AOptionLoadEvent*)
{
	map->DeserialiseOptions(*options);
	map->SerialiseOptions(*options);
	return true;
}

// Keys and their commands

bool AInputMap::IsInput(int doodad, AGUICommands::eSimJPCommandEnum command)
{
	for (auto it = m_oCommands.Find(doodad); !it.IsOver() && it->first == doodad; it.Next())
		if (it->second == command)
			return true;
	return false;
}

void AInputMap::AddInputMapping(AGUICommands::eSimJPCommandEnum command, int doodad, Toshi::TInputInterface::EventType)
{
	if (IsInput(doodad, command))
		return;
	m_oCommands.Insert(doodad, command);
	m_oDoodads.Insert(command, doodad);
}

void AInputMap::ClearInputMapping(AGUICommands::eSimJPCommandEnum command)
{
	RemoveValue(m_oCommands, command);
	RemoveKey(m_oDoodads, command);
}

void AInputMap::ClearInputMapping(int doodad)
{
	RemoveKey(m_oCommands, doodad);
	RemoveValue(m_oDoodads, doodad);
}

AInputMap::Commands::Iterator AInputMap::FindInputMapping(int doodad)
{
	return m_oCommands.Find(doodad);
}

AInputMap::Doodads::Iterator AInputMap::FindInputMapping(AGUICommands::eSimJPCommandEnum command)
{
	return m_oDoodads.Find(command);
}

AGUICommands::eSimJPCommandEnum AInputMap::GetNextInputMapping(int doodad, Commands::Iterator& position)
{
	if (position.IsOver() || position->first != doodad)
		return AGUICommands::COMMAND_NOT_FOUND;
	const AGUICommands::eSimJPCommandEnum command = position->second;
	position.Next();
	return command;
}

int AInputMap::GetNextInputMapping(AGUICommands::eSimJPCommandEnum command, Doodads::Iterator& position)
{
	if (position.IsOver() || position->first != command)
		return NO_DOODAD;
	const int doodad = position->second;
	position.Next();
	return doodad;
}

int AInputMap::FindDoodad(AGUICommands::eSimJPCommandEnum command)
{
	int controllerDoodad = NO_DOODAD;
	int key = NO_DOODAD;
	for (auto it = m_oCommands.Begin(); !it.IsOver(); it.Next())
	{
		if (it->second != command)
			continue;
		if (it->first >= FIRST_CONTROLLER_DOODAD && it->first <= LAST_CONTROLLER_DOODAD)
			controllerDoodad = it->first;
		else if (it->first >= FIRST_KEY && it->first <= LAST_KEY)
			key = it->first;
		else
			return it->first;
	}
	return key != NO_DOODAD ? key : controllerDoodad;
}

int AInputMap::FindDisplayDoodad(AGUICommands::eSimJPCommandEnum command)
{
	for (auto it = m_oDisplayCommands.Begin(); !it.IsOver(); it.Next())
		if (it->second == command)
			return it->first;
	return NO_DOODAD;
}

TLString AInputMap::GetMappedName(AGUICommands::eSimJPCommandEnum command)
{
	int doodad = FindDisplayDoodad(command);
	if (doodad == NO_DOODAD)
		doodad = FindDoodad(command);
	return doodad == NO_DOODAD ? TLString() : GetDoodadLabel(doodad);
}

// Names

void AInputMap::AddInputName(int doodad, int text, const char* name)
{
	m_aNames.push_back({doodad, TSystem::GetLocale()->Get(text), TSystem::GetCStringPool()->Get(name)});
}

int AInputMap::FindDoodad(const TPCString& name)
{
	for (const jpog::InputName& input : m_aNames)
		if (input.sName == name)
			return input.iDoodad;
	return DOODAD_NOT_FOUND;
}

TLString AInputMap::GetDoodadLabel(int doodad)
{
	const jpog::InputName* name = FindName(m_aNames, doodad);
	return name ? name->sLabel : TLString();
}

TPCString AInputMap::GetDoodadName(int doodad)
{
	const jpog::InputName* name = FindName(m_aNames, doodad);
	return name ? name->sName : TPCString();
}

// Other options

bool AInputMap::IsFlagSet(Flag flag) const
{
	return (m_uiFlags & 1u << flag) != 0;
}

unsigned int AInputMap::GetFlags() const
{
	return m_uiFlags;
}

void AInputMap::SetFlag(Flag flag)
{
	m_uiFlags |= 1u << flag;
}

void AInputMap::ClearFlag(Flag flag)
{
	m_uiFlags &= ~(1u << flag);
}

AInputMap::Flag AInputMap::FindFlag(const TPCString& name) const
{
	for (int i = 0; i < FLAG_COUNT; ++i)
		if (m_aFlagNames[i] == name)
			return static_cast<Flag>(i);
	return FLAG_NONE;
}

TPCString AInputMap::GetFlagName(Flag flag) const
{
	return m_aFlagNames[flag];
}

const PPropertyValue& AInputMap::GetProperty(Property property) const
{
	return m_aProperties[property];
}

void AInputMap::SetProperty(Property property, const PPropertyValue& value)
{
	m_aProperties[property] = value;
}

AInputMap::Property AInputMap::FindProperty(const TPCString& name) const
{
	for (int i = 0; i < PROPERTY_COUNT; ++i)
		if (m_aPropertyNames[i] == name)
			return static_cast<Property>(i);
	return PROPERTY_NONE;
}

TPCString AInputMap::GetPropertyName(Property property) const
{
	return m_aPropertyNames[property];
}
