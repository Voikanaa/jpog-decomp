#include "toshi/gui/TGUIWidgetAction.h"

#include "toshi/kernel/memory/TFreeList.h"

namespace Toshi
{

TFreeList TGUIWidgetAction::ms_oFreelist(sizeof(TGUIWidgetAction), 0, 8, const_cast<char*>("TGUIWidgetAction"));

TGUIWidgetAction::TGUIWidgetAction(int doodad, const TLString& label, int command, bool enabled)
    : m_oEmitter(this), m_iDoodad(doodad), m_oLabel(label), m_iCommand(command), m_bEnabled(enabled)
{
}

// The copy isn't in the list and has no listeners; the original copies the links of both.
TGUIWidgetAction::TGUIWidgetAction(const TGUIWidgetAction& other)
    : TGUIWidgetAction(other.m_iDoodad, other.m_oLabel, other.m_iCommand, other.m_bEnabled)
{
}

TGUIWidgetAction::~TGUIWidgetAction()
{
}

TGUIWidgetAction& TGUIWidgetAction::operator=(const TGUIWidgetAction& other)
{
	m_iDoodad = other.m_iDoodad;
	m_oLabel = other.m_oLabel;
	m_iCommand = other.m_iCommand;
	m_bEnabled = other.m_bEnabled;
	return *this;
}

void* TGUIWidgetAction::operator new(std::size_t size)
{
	return ms_oFreelist.New(static_cast<unsigned int>(size));
}

void* TGUIWidgetAction::operator new(std::size_t size, char*, int)
{
	return ms_oFreelist.New(static_cast<unsigned int>(size));
}

void* TGUIWidgetAction::operator new(std::size_t, void* place)
{
	return place;
}

void TGUIWidgetAction::operator delete(void* memory)
{
	ms_oFreelist.Delete(memory);
}

TFreeList& TGUIWidgetAction::GetFreeList()
{
	return ms_oFreelist;
}

int TGUIWidgetAction::GetDoodadID() const
{
	return m_iDoodad;
}

int TGUIWidgetAction::GetCommandID() const
{
	return m_iCommand;
}

TLString TGUIWidgetAction::GetLabel() const
{
	return m_oLabel;
}

void TGUIWidgetAction::SetLabel(const TLString& label)
{
	m_oLabel = label;
}

bool TGUIWidgetAction::IsEnabled() const
{
	return m_bEnabled;
}

void TGUIWidgetAction::SetEnabled(bool enabled)
{
	m_bEnabled = enabled;
}

void TGUIWidgetAction::Throw(TGUIWidget* widget)
{
	Event event{widget};
	m_oEmitter.Throw(&event);
}

} // namespace Toshi
