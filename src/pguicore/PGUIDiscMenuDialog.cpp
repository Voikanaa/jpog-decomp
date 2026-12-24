#include "pguicore/PGUIDiscMenuDialog.h"

#include "pguicore/PGUIDiscLayout.h"
#include "pguicore/PGUIMenuTree.h"
#include "pguicore/WidgetHelpers.h"
#include "toshi/kernel/math/TVector2.h"

#include <cmath>

using namespace jpog::pguicore;
using namespace Toshi;

namespace
{

// The sticks, as in TInputDXInterface.
constexpr int DOODAD_STICK_1 = 0x10019;
constexpr int DOODAD_STICK_2 = 0x1001B;
constexpr int DOODAD_STICK_3 = 0x20001;

// How far to move a stick: less once an item is selected.
constexpr float STICK_MINIMUM = 0.75f;
constexpr float STICK_MINIMUM_SELECTED = 0.5f;

// From 0 up to a whole turn.
float NormaliseToTurn(float angle)
{
	TMath::NormaliseAngle(angle);
	return angle < 0.0f ? angle + TMath::TWO_PI : angle;
}

// Which of the layout's slots is in a direction. The original adds up in double and rounds each result to float.
int FindSlot(const PGUIDiscLayout& layout, int childCount, float x, float y)
{
	double angle = std::atan2(static_cast<double>(y), static_cast<double>(x));
	if (angle < 0.0)
		angle = static_cast<float>(angle + static_cast<double>(TMath::TWO_PI));
	const float offset = NormaliseToTurn(layout.GetOffsetAngle());
	const int slotCount = layout.GetSlotCount() > 0 ? layout.GetSlotCount() : childCount;
	const float slotAngle = TMath::TWO_PI / static_cast<float>(slotCount);
	// The original takes the middle of the slots, and then their numbers, the wrong way around for anticlockwise, and
	// finds only the first.
	const bool isAnticlockwise = layout.GetFlowDirection() == PGUIDiscLayout::FLOW_ANTICLOCKWISE;
	const float difference = static_cast<float>(angle - static_cast<double>(offset));
	const float turned = NormaliseToTurn((isAnticlockwise ? -difference : difference) + slotAngle * 0.5f);
	return static_cast<int>(turned / slotAngle);
}

} // namespace

PGUI_DEFINE_WIDGET(PGUIDiscMenuDialog, PGUIMenuDialog)

void PGUIDiscMenuDialog::InitialiseStatic()
{
	PropertyLists<PGUIDiscMenuDialog> properties(ms_oPropertySet, ms_oPropertySetOrdered,
	                                             PGUIMenuDialog::ms_oPropertySet);
	ms_widget_info = RegisterWidgetClass("PGUIDiscMenuDialog", "Disc Menu Dialog", ms_oPropertySetOrdered,
	                                     PGUIMenuDialog::ms_widget_info, true, 0, {});
}

PGUIDiscMenuDialog::PGUIDiscMenuDialog()
{
	m_pWidgetInfo = ms_widget_info;
}

PGUIDiscMenuDialog::PGUIDiscMenuDialog(const PGUIDiscMenuDialog& other) : PGUIMenuDialog(other)
{
}

PGUIDiscMenuDialog* PGUIDiscMenuDialog::Clone() const
{
	return new PGUIDiscMenuDialog(*this);
}

// The directions are the sticks'.
bool PGUIDiscMenuDialog::OnButtonPress(TInputInterface::InputEvent* event, int action)
{
	return (action & ACTION_DIRECTIONS) != 0 || PGUIMenuDialog::OnButtonPress(event, action);
}

bool PGUIDiscMenuDialog::OnButtonRelease(TInputInterface::InputEvent* event, int action)
{
	return (action & ACTION_DIRECTIONS) != 0 || PGUIMenuDialog::OnButtonRelease(event, action);
}

bool PGUIDiscMenuDialog::OnAxisMove(TInputInterface::InputEvent* event, int action)
{
	const int doodad = event->GetDoodad();
	if (doodad != DOODAD_STICK_1 && doodad != DOODAD_STICK_2 && doodad != DOODAD_STICK_3)
		return PGUIMenuDialog::OnAxisMove(event, action);
	const float x = event->GetMagnitudeFloat(0);
	const float y = event->GetMagnitudeFloat(1);
	if (TVector2(x, y).Magnitude() < (m_pSelectedItem != nullptr ? STICK_MINIMUM_SELECTED : STICK_MINIMUM))
		return true;
	// The original crashes without the bucket, and doesn't check what layout it has.
	const TGUILayoutManager* layout = m_pBucket != nullptr ? m_pBucket->GetLayoutManager() : nullptr;
	if (layout == nullptr || !layout->IsA(PGUIDiscLayout::m_sClass) || m_pBucket->GetChildCount() == 0)
		return true;
	const int slot = FindSlot(*static_cast<const PGUIDiscLayout*>(layout), m_pBucket->GetChildCount(), x, y);
	PGUIMenuTreeItem* item = GetItemAtIndex(slot); // null for an empty slot
	if (item != nullptr && item != m_pSelectedItem && item->CanSelect())
	{
		PlayWidgetSound(*this, "PGUIMenuTree", "navigate");
		m_pMenuTree->SetSelectedItem(item);
	}
	return true;
}

void PGUIDiscMenuDialog::Pack()
{
	PGUIMenuDialog::Pack();
}

void PGUIDiscMenuDialog::Layout(short width, short height)
{
	PGUIMenuDialog::Layout(width, height);
}

void PGUIDiscMenuDialog::UpdatePosition(int& x, int& y)
{
	if (m_eLevel == PGUIMenuTreeItemStyle::DISPLAY_PREVIOUS)
		return;
	const TGUIScreen* screen = GetScreen();
	const int halfWidth = m_iWidth / 2;
	const int halfHeight = m_iHeight / 2;
	int middleX = std::max(x, m_pMenuTree->GetScreenMarginLeft() + halfWidth);
	middleX = std::min(middleX, screen->GetWidth() - m_pMenuTree->GetScreenMarginRight() - halfWidth);
	int middleY = std::min(y, screen->GetHeight() - m_pMenuTree->GetScreenMarginBottom() - halfHeight);
	middleY = std::max(middleY, m_pMenuTree->GetScreenMarginTop() + halfHeight);
	SetPosition(middleX - halfWidth, middleY - halfHeight);
	// The original crashes if no item is selected.
	if (m_eLevel == PGUIMenuTreeItemStyle::DISPLAY_NEXT || m_pSelectedButton == nullptr)
		return;
	m_pSelectedButton->TransformWidgetToDevice(0, 0, x, y);
	x -= m_pSelectedButton->GetWidth() / 2; // as in the original, not the middle
	y -= m_pSelectedButton->GetHeight() / 2;
}

void PGUIDiscMenuDialog::UpdateSelection()
{
	if (m_pSelectedButton == nullptr)
		return;
	m_pSelectedButton->SetState(STATE_FOCUSED, IsState(STATE_FOCUSED));
	m_pSelectedButton->SetStyle(m_pSelectedItem->GetStyle()->GetSelectedItemStyle(m_eLevel));
	m_pSelectedButton->Layout(-1, -1);
	m_pSelectedButton->Pack();
}
