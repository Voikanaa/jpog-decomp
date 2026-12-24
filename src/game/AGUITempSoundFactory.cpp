#include "game/AGUITempSoundFactory.h"

#include "ppropertyparser/PPropertyName.h"

#include <new>

using namespace Toshi;

namespace
{

struct WidgetSound
{
	const char* widget;
	const char* event;
	short sound;
};

// From the original's constructor (SimJP.exe 0x67EC30).
constexpr WidgetSound kWidgetSounds[] = {
    {"TGUIScreen", "navigate", 1},
    {"TGUIScreen", "navigate_fail", 11},
    {"PGUIButton", "down", 0},
    {"PGUIButton", "up", -1},
    {"PGUISliderBar", "increment", 0},
    {"PGUISliderBar", "decrement", 0},
    {"PGUISliderBar", "increment_fail", 11},
    {"PGUISliderBar", "decrement_fail", 11},
    {"PGUISliderBar", "knobdown", 0},
    {"PGUISliderBar", "knobup", -1},
    {"PGUIListBox", "increment", 0},
    {"PGUIListBox", "decrement", 0},
    {"PGUIListBox", "increment_fail", 11},
    {"PGUIListBox", "decrement_fail", 11},
    {"PGUIListBox", "select", 3},
    {"PGUIListBox", "select_fail", 11},
    {"PGUITableBox", "increment", 0},
    {"PGUITableBox", "decrement", 0},
    {"PGUITableBox", "increment_fail", 11},
    {"PGUITableBox", "decrement_fail", 11},
    {"PGUITableBox", "select", 3},
    {"PGUITableBox", "select_fail", 11},
    {"PGUIMenuTree", "navigate", 1},
    {"PGUIMenuTree", "descend", 6},
    {"PGUIMenuTree", "descend_fail", 11},
    {"PGUIMenuTree", "ascend", 2},
    {"PGUIMenuTree", "ascend_fail", 11},
    {"PGUIMenuTree", "select", 3},
    {"PGUIMenuTree", "select_fail", 11},
    {"PGUIMenuTree", "exit", 2},
};

} // namespace

// The version is assumed, as for the placeholder tasks (ASystemTasks.h).
TClass AGUITempSoundFactory::m_sClass("AGUITempSoundFactory", &TGUISoundFactory::m_sClass, CreateObject,
                                      CreateObjectInPlace, InitialiseStatic, DeinitialiseStatic, 0x10000);

AGUITempSoundFactory::AGUITempSoundFactory()
{
}

AGUITempSoundFactory::~AGUITempSoundFactory()
{
}

TClass& AGUITempSoundFactory::GetClass() const
{
	return m_sClass;
}

short AGUITempSoundFactory::GetSoundID(const PPropertyName& name)
{
	return FindSoundID(name);
}

short AGUITempSoundFactory::FindSoundID(const PPropertyName& name)
{
	if (name.GetName().IsEmpty() || name.GetSubName().IsEmpty())
		return -1;
	for (const WidgetSound& entry : kWidgetSounds)
	{
		if (*name.GetName() == entry.widget && *name.GetSubName() == entry.event)
			return entry.sound;
	}
	return -1;
}

PPropertyName AGUITempSoundFactory::GetSoundName(short) const
{
	return PPropertyName();
}

TObject* TSTDCALL AGUITempSoundFactory::CreateObject()
{
	return new AGUITempSoundFactory();
}

TObject* TSTDCALL AGUITempSoundFactory::CreateObjectInPlace(void* memory)
{
	return memory == nullptr ? nullptr : new (memory) AGUITempSoundFactory();
}

void TSTDCALL AGUITempSoundFactory::InitialiseStatic()
{
}

void TSTDCALL AGUITempSoundFactory::DeinitialiseStatic()
{
}
