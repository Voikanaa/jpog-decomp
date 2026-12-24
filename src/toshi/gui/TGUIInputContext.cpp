#include "toshi/gui/TGUIInputContext.h"

#include "toshi/gui/TGUIActionMap.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/gui/TGUIWidgetAction.h"
#include "toshi/gui/TGUIWidgetInfo.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/render/DefineClass.h"

namespace Toshi
{

JPOG_DEFINE_ABSTRACT_CLASS(TGUIInputContext, TObject)

TGUIInputContext::TGUIInputContext() : m_oInputMappings(10, 0)
{
}

TGUIInputContext::~TGUIInputContext()
{
}

void TGUIInputContext::UpdateStatusDisplay()
{
	if (m_pScreen == nullptr || m_pScreen->GetInterface() == nullptr || m_pScreen->GetFocusedWidget() == nullptr)
		return;
	TGUIActionMap& actions = *m_pScreen->GetInterface()->GetActionMap();
	TGUIWidget* const widget = m_pScreen->GetFocusedWidget();
	for (ContextCommandInfo* info = m_oContextCommands.Begin(); info != m_oContextCommands.End(); info = info->Next())
	{
		const unsigned int used =
		    actions.TranslateDoodadToAction(info->m_iDoodad) & widget->GetWidgetInfo()->GetInputActions();
		if (used != 0)
			SetContextCommand(*info, 0, actions.GetActionLabel(used));

		TDList<TGUIWidgetAction>& widgetActions = widget->GetActionList();
		for (TGUIWidgetAction* action = widgetActions.Head(); action != nullptr; action = widgetActions.Next(action))
		{
			if (action->GetDoodadID() == info->m_iDoodad && action->IsEnabled())
			{
				SetContextCommand(*info, action->GetCommandID(), action->GetLabel());
				break;
			}
		}
	}
}

void TGUIInputContext::FireWidgetAction(TGUIWidget*, TGUIWidgetAction*)
{
}

void TGUIInputContext::SetScreen(TGUIScreen* screen)
{
	m_pScreen = screen;
}

void TGUIInputContext::AddContextCommand(int doodad)
{
	m_oContextCommands.InsertTail(new ContextCommandInfo(doodad));
}

void TGUIInputContext::RemoveContextCommand(int doodad)
{
	for (ContextCommandInfo* info = m_oContextCommands.Begin(); info != m_oContextCommands.End(); info = info->Next())
	{
		if (info->m_iDoodad == doodad)
		{
			m_oContextCommands.Remove(info);
			delete info;
			return;
		}
	}
}

void TGUIInputContext::AddInputMapping(int action, int doodad)
{
	int index = 0;
	while (index < m_oInputMappings.GetNumElements() && m_oInputMappings[index].first <= doodad)
		++index;
	InputMapping mapping;
	mapping.first = doodad;
	mapping.second = action;
	m_oInputMappings.Insert(index, mapping);
}

bool TGUIInputContext::IsInput(int doodad, int action)
{
	for (int i = 0; i < m_oInputMappings.GetNumElements(); ++i)
	{
		if (m_oInputMappings[i].first == doodad && m_oInputMappings[i].second == action)
			return true;
	}
	return false;
}

TArray<TGUIInputContext::InputMapping>::Iterator TGUIInputContext::FindInputMapping(
    const TInputInterface::InputEvent* event)
{
	for (int i = 0; i < m_oInputMappings.GetNumElements(); ++i)
	{
		if (m_oInputMappings[i].first == event->GetDoodad())
			return {i, &m_oInputMappings};
	}
	return {-1, &m_oInputMappings};
}

int TGUIInputContext::GetNextInputMapping(const TInputInterface::InputEvent* event,
                                          TArray<InputMapping>::Iterator& position)
{
	if (position.IsOver() || position->first != event->GetDoodad())
		return -1;
	const int action = position->second;
	position.Next();
	return action;
}

} // namespace Toshi
