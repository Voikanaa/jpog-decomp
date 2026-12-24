#include "toshi/gui/TGUIActionMap.h"

#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

#include <bit>

namespace Toshi
{

JPOG_DEFINE_CLASS(TGUIActionMap, TObject)

namespace
{

// The names of the labels in the string files, by the number of the action's bit.
struct ActionLabel
{
	int m_iBit;
	const char* m_szName;
};

constexpr ActionLabel ACTION_LABELS[] = {
    {0, "TGUIActionMap_Select"},         {1, "TGUIActionMap_Back"},          {2, "TGUIActionMap_Forward"},
    {5, "TGUIActionMap_Previous"},       {6, "TGUIActionMap_Next"},          {7, "TGUIActionMap_SetOn"},
    {8, "TGUIActionMap_SetOff"},         {9, "TGUIActionMap_NavigateNorth"}, {10, "TGUIActionMap_NavigateEast"},
    {11, "TGUIActionMap_NavigateSouth"}, {12, "TGUIActionMap_NavigateWest"}, {13, "TGUIActionMap_Pointer"},
    {16, "TGUIActionMap_Toggle"},        {27, "TGUIActionMap_Context1"},     {28, "TGUIActionMap_Context2"},
    {29, "TGUIActionMap_Context3"},      {30, "TGUIActionMap_Context4"},
};

} // namespace

TGUIActionMap::TGUIActionMap()
{
}

TGUIActionMap::~TGUIActionMap()
{
}

void TGUIActionMap::Create()
{
	TLocale& locale = *TSystem::GetLocale();
	for (const ActionLabel& label : ACTION_LABELS)
		m_aLabels[label.m_iBit] = locale.Get(label.m_szName);
}

void TGUIActionMap::AddActionMapping(int doodad, unsigned int actions)
{
	const int index = m_oActions.FindFirst(doodad);
	if (index != -1)
		m_oActions[index].second |= actions;
	else
		m_oActions.Insert(doodad, actions);
}

unsigned int TGUIActionMap::TranslateDoodadToAction(int doodad)
{
	const int index = m_oActions.FindFirst(doodad);
	return index != -1 ? m_oActions[index].second : 0;
}

TLString TGUIActionMap::GetActionLabel(unsigned int action)
{
	return action != 0 ? m_aLabels[std::bit_width(action) - 1] : TLString();
}

} // namespace Toshi
