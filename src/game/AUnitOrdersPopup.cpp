#include "game/AUnitOrdersPopup.h"

#include "game/AUnit.h"
#include "game/AUnitOrders.h"
#include "game/StateLink.h"
#include "pguicore/PGUIButton.h"
#include "pguicore/PGUIDialog.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUIStyle.h"
#include "toshi/gui/TGUIWidgetInfo.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AUnitOrdersPopup, AUnitDialog)

AUnitOrdersPopup::AUnitOrdersPopup() : AUnitDialog("AUnitOrdersPopup", AGUISystem::DIALOG_RIGHT)
{
	TGUIWidget& bucket = *m_pGUIDialog->FindNamedChild("ButtonBucket");
	Toshi::TGUIStyle* style =
	    jpog::GetGUIInterface()->FindStyleInstance(Toshi::TSystem::GetCStringPool()->Get("tActionButton"));
	bucket.DeleteAllWidgets();
	for (int i = 0; i < BUTTON_COUNT; ++i)
	{
		auto* button = static_cast<PGUIButton*>(style->GetWidgetInfo()->GetTClass()->CreateObject());
		m_apButtons[i] = button;
		button->SetStyle(style);
		button->SetSizeMode(TGUIWidget::SIZE_FREE, TGUIWidget::SIZE_FREE);
		bucket.AddWidget(button, false);
		m_aoListeners[i].Connect(button->GetActionEmitter(), this, OnActionEvent, 0);
	}
	for (int i = 0; i < BUTTON_COUNT; ++i)
	{
		m_pGUIDialog->SetFocusNeighbour(m_apButtons[i], TGUIWidget::NEIGHBOUR_UP,
		                                m_apButtons[(i + BUTTON_COUNT - 1) % BUTTON_COUNT]);
		m_pGUIDialog->SetFocusNeighbour(m_apButtons[i], TGUIWidget::NEIGHBOUR_DOWN,
		                                m_apButtons[(i + 1) % BUTTON_COUNT]);
	}
	m_pGUIDialog->SetDefaultFocus(m_apButtons[0]);
}

AUnitOrdersPopup::~AUnitOrdersPopup() = default;

void AUnitOrdersPopup::AttachUnit(Toshi::TManagedPtr<AUnitProxy> unit)
{
	AUnitDialog::AttachUnit(unit);
	const AUnitOrders& orders = *unit->GetUnit()->GetOrders();
	m_iOrderCount = 0;
	TGUIWidget* firstAllowed = nullptr;
	const AUnitOrder* order = nullptr;
	while (m_iOrderCount < BUTTON_COUNT && (order = orders.FindOrder(AUnitOrder::TYPE_ORDERS, order)) != nullptr)
	{
		PGUIButton& button = *m_apButtons[m_iOrderCount];
		const bool isAllowed = order->is_allowed(unit->GetUnit());
		button.SetParameter(0, order->GetLabel());
		button.SetState(TGUIWidget::STATE_VISIBLE, true);
		button.SetState(TGUIWidget::STATE_ENABLED, isAllowed);
		if (isAllowed && !firstAllowed)
			firstAllowed = &button;
		m_apOrders[m_iOrderCount++] = order;
	}
	for (int i = m_iOrderCount; i < BUTTON_COUNT; ++i)
		m_apButtons[i]->SetState(TGUIWidget::STATE_VISIBLE, false);
	m_pGUIDialog->SetDefaultFocus(firstAllowed);
	m_pGUIDialog->Layout(-1, -1);
	m_pGUIDialog->Pack();
}

bool AUnitOrdersPopup::OnActionEvent(PGUIButton* button, Toshi::TGUIActionEvent*)
{
	for (int i = 0; i < m_iOrderCount; ++i)
	{
		if (button != m_apButtons[i])
			continue;
		const AUnitOrder& order = *m_apOrders[i];
		// The original gives the name to a function that expects UTF-16.
		Toshi::TCString text;
		text.Format("AUnitOrdersPopup::OnActionEvent() - executing <%s>\n", order.GetName().GetCString().GetString(0));
		Toshi::TWString(text).Print();
		order.execute(m_pUnit->GetUnit());
		break;
	}
	return true;
}

bool TSTDCALL AUnitOrdersPopup::OnActionEvent(AUnitOrdersPopup* popup, PGUIButton* button,
                                              Toshi::TGUIActionEvent* event)
{
	return popup->OnActionEvent(button, event);
}
