#include "game/AUnitSelectionHudElement.h"

#include "game/AGUISystem.h"
#include "game/AMiniGameState.h"
#include "toshi/gui/TGUIDisplayContext.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/DefineClass.h"

using namespace Toshi;

namespace
{

constexpr unsigned int COMPONENT_UNIT_SELECTION = 8;
constexpr int SELECTION_TYPE_BOX = 2;

} // namespace

JPOG_DEFINE_CLASS(AUnitSelectionHudElement, AHudElement)

const TCString AUnitSelectionHudElement::m_scoEmpty;

AUnitSelectionHudElement::AUnitSelectionHudElement() = default;

AUnitSelectionHudElement::AUnitSelectionHudElement(const AUnitSelectionHudElement& other) = default;

AUnitSelectionHudElement::~AUnitSelectionHudElement() = default;

bool AUnitSelectionHudElement::Init()
{
	AHudElement::Init();
	const TManagedPtr<TGUIInterface> gui = AGUISystem::GetGUISystem()->GetGUIInterface();
	TCStringPool* names = TSystem::GetCStringPool();
	m_pFont = gui->FindFont(names->Get("Jungle14"));
	m_pTopLeft = gui->FindTextureSection(names->Get("UnitSelBracket_tl"));
	m_pTopRight = gui->FindTextureSection(names->Get("UnitSelBracket_tr"));
	m_pBottomLeft = gui->FindTextureSection(names->Get("UnitSelBracket_bl"));
	m_pBottomRight = gui->FindTextureSection(names->Get("UnitSelBracket_br"));
	return true;
}

int AUnitSelectionHudElement::GetWidth() const
{
	return 0;
}

int AUnitSelectionHudElement::GetHeight() const
{
	return 0;
}

void AUnitSelectionHudElement::GetPosition(int& x, int& y) const
{
	x = -1;
	y = -1;
}

void AUnitSelectionHudElement::GetBBox(TGUIRectangle& rectangle) const
{
	rectangle = TGUIRectangle();
}

void AUnitSelectionHudElement::SetPosition(int, int)
{
}

void AUnitSelectionHudElement::SetSize(int, int)
{
}

void AUnitSelectionHudElement::SetHudVisibility(AGUIGameHUD::HUDComponents components)
{
	SetEnabled((components & COMPONENT_UNIT_SELECTION) != 0);
}

void AUnitSelectionHudElement::OnChangeVisibility(bool isShown)
{
	m_oPaintListener.Disconnect();
	if (isShown)
		m_oPaintListener.Connect(AGUISystem::GetGUISystem()->GetScreen()->GetPaintEmitter(), this, OnGuiPaintHandler,
		                         0);
}

// The selection

void AUnitSelectionHudElement::ResetSelection()
{
	for (int i = 0; i < m_oItems.GetNumElements(); ++i)
		m_oItems[i].m_pUnit = nullptr;
	m_oItems.Clear();
	SetVisible(false);
}

AUnitSelectionHudElement::SelectedItem* AUnitSelectionHudElement::AddBoxSelectionUnit(
    const TManagedPtr<AUnitProxy>& unit, const TGUIColour& colour, const TCString& text)
{
	SelectedItem item;
	item.m_eType = SelectedItem::TYPE_BOX;
	item.m_pUnit = unit;
	item.m_oColour = colour;
	item.m_sText = text;
	SelectedItem& added = m_oItems.Push(item);
	SetVisible(true);
	return &added;
}

AUnitSelectionHudElement::SelectionListener& AUnitSelectionHudElement::GetUnitSelectionListener()
{
	return m_oSelectionListener;
}

bool AUnitSelectionHudElement::OnUnitSelection(AUnitSelectionHudElement* element, AUnitSelection*,
                                               AUnitSelection::UnitSelectionEvent* event)
{
	element->ResetSelection();
	const TManagedPtr<AUnitProxy> unit = event->GetUnit();
	if (unit && unit->GetUnit() && event->GetType() == SELECTION_TYPE_BOX)
		element->AddBoxSelectionUnit(unit, event->GetColour(), m_scoEmpty);
	return true;
}

// Painting. Quirk `selection-twice`: the screen throws its event before and after its widgets, so everything is drawn
// twice.

void AUnitSelectionHudElement::DrawSelectionBoxItem(const SelectedItem& item, TGUIDisplayContext& context)
{
	AUnit* unit = item.m_pUnit ? item.m_pUnit->GetUnit() : nullptr;
	if (unit == nullptr)
		return;
	TGUIRectangle box; // quirk `selection-corner`: in the corner of the screen if the unit can't be seen
	AMiniGameState::GetScreenBBox(unit, box);
	const auto drawCorner = [&](const TGUITextureSection* section, bool isRight, bool isBottom)
	{
		const int size = section->GetWidth(); // they are square
		context.DrawTextureSection(section, item.m_oColour, isRight ? box.iX + box.iWidth - size : box.iX,
		                           isBottom ? box.iY + box.iHeight - size : box.iY, size, size, ALIGN_STRETCH,
		                           ALIGN_STRETCH);
	};
	drawCorner(m_pTopLeft, false, false);
	drawCorner(m_pTopRight, true, false);
	drawCorner(m_pBottomLeft, false, true);
	drawCorner(m_pBottomRight, true, true);
	if (item.m_sText != m_scoEmpty)
		context.DrawLabel(&box, m_pFont, item.m_oColour, TWString(item.m_sText), false);
}

bool AUnitSelectionHudElement::OnGuiPaint(TGUIScreen* screen, TGUIScreenPaintEvent*)
{
	for (int i = 0; i < m_oItems.GetNumElements(); ++i)
	{
		if (m_oItems[i].m_eType == SelectedItem::TYPE_BOX)
			DrawSelectionBoxItem(m_oItems[i], *screen->GetDisplayContext());
	}
	return true;
}

bool AUnitSelectionHudElement::OnGuiPaintHandler(AUnitSelectionHudElement* element, TGUIScreen* screen,
                                                 TGUIScreenPaintEvent* event)
{
	return !element->IsShown() || element->OnGuiPaint(screen, event);
}

bool AUnitSelectionHudElement::OnWorldRender(TViewport*, TViewport::RenderEvent*)
{
	return true;
}

bool AUnitSelectionHudElement::OnWorldRender(AUnitSelectionHudElement* element, TViewport* viewport,
                                             TViewport::RenderEvent* event)
{
	return element->OnWorldRender(viewport, event);
}
