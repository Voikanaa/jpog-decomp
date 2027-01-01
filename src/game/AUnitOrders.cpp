#include "game/AUnitOrders.h"

#include "game/AFeatureInfo.h"
#include "game/AGUIMenuItem.h"
#include "game/AUnit.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/gui/TGUIWidget.h"
#include "toshi/kernel/TSystem.h"

using Toshi::TGUIWidget;
using Toshi::TLString;
using Toshi::TPCString;

AUnitOrder::AUnitOrder(Type type, const TPCString& name, const TLString& label, Hack& functions)
    : m_eType(type), m_sName(name), m_sLabel(label), m_oFunctions(functions)
{
}

AUnitOrder::AUnitOrder(const AUnitOrder& other)
    : TNode(), m_eType(other.m_eType), m_sName(other.m_sName), m_sLabel(other.m_sLabel),
      m_oFunctions(other.m_oFunctions)
{
}

AUnitOrder::~AUnitOrder() = default;

AUnitOrder& AUnitOrder::operator=(const AUnitOrder& other)
{
	m_eType = other.m_eType;
	m_sName = other.m_sName;
	m_sLabel = other.m_sLabel;
	m_oFunctions = other.m_oFunctions;
	return *this;
}

AUnitOrder::Type AUnitOrder::GetType() const
{
	return m_eType;
}

TPCString AUnitOrder::GetName() const
{
	return m_sName;
}

TLString AUnitOrder::GetLabel() const
{
	return m_sLabel;
}

bool AUnitOrder::is_allowed(AUnit* unit) const
{
	return m_oFunctions.m_fnIsAllowed && jpog::GetFeatureInfo().IsFeatureAllowed(m_sName) &&
	       (unit->*m_oFunctions.m_fnIsAllowed)();
}

bool AUnitOrder::execute(AUnit* unit) const
{
	return m_oFunctions.m_fnExecute && (unit->*m_oFunctions.m_fnExecute)();
}

AUnitOrders::AUnitOrders()
    : m_pCommandMenu(
          new AGUIMenuItem(jpog::GetOrderMenuStyle(), TGUIWidget::STATE_VISIBLE | TGUIWidget::STATE_ENABLED)),
      m_pOrderMenu(nullptr)
{
}

AUnitOrders::AUnitOrders(const AUnitOrders& other)
    : m_pCommandMenu(other.m_pCommandMenu ? other.m_pCommandMenu->Clone() : nullptr),
      m_pOrderMenu(other.m_pOrderMenu ? other.m_pOrderMenu->Clone() : nullptr)
{
	for (const AUnitOrder* order = other.m_oOrders.Begin(); order != other.m_oOrders.End(); order = order->Next())
		m_oOrders.InsertTail(new AUnitOrder(*order));
}

AUnitOrders::~AUnitOrders() = default;

void AUnitOrders::AddOrder(AUnitOrder::Type type, const TPCString& name, const TLString& label, const TLString& hint,
                           AUnitOrder::Hack& functions)
{
	Toshi::TGUITextureSection* picture = jpog::FindTextureSection(name);
	m_oOrders.InsertTail(new AUnitOrder(type, name, label, functions));

	auto* item =
	    new AGUIMenuItem(m_pCommandMenu->GetStyle(), name, hint, PPropertyValue(label), PPropertyValue(picture),
	                     AGUIMenuItem::ITEM_COMMAND, TGUIWidget::STATE_VISIBLE | TGUIWidget::STATE_ENABLED);
	if (type == AUnitOrder::TYPE_ORDERS)
	{
		m_pOrderMenu->AddItem(item);
	}
	else if (type >= AUnitOrder::TYPE_COMMAND && type <= AUnitOrder::TYPE_COMMAND_LAST)
	{
		if (!m_pOrderMenu && name == Toshi::TSystem::GetCStringPool()->Get("Order_Orders"))
			m_pOrderMenu = item->Clone();
		m_pCommandMenu->AddItem(item);
	}
	else
	{
		delete item; // the original leaks it
	}
}

const AUnitOrder* AUnitOrders::FindOrder(AUnitOrder::Type type, const AUnitOrder* previous) const
{
	for (const AUnitOrder* order = previous ? previous->Next() : m_oOrders.Begin(); order != m_oOrders.End();
	     order = order->Next())
	{
		if (order->GetType() == type)
			return order;
	}
	return nullptr;
}

const AUnitOrder* AUnitOrders::FindOrder(const TPCString& name, const AUnitOrder* previous) const
{
	for (const AUnitOrder* order = previous ? previous->Next() : m_oOrders.Begin(); order != m_oOrders.End();
	     order = order->Next())
	{
		if (order->GetName() == name)
			return order;
	}
	return nullptr;
}

AGUIMenuItem* AUnitOrders::GetCommandMenu()
{
	return m_pCommandMenu;
}

AGUIMenuItem* AUnitOrders::GetOrderMenu()
{
	return m_pOrderMenu;
}

bool jpog::HasOrders(const AUnitOrders& orders)
{
	return !orders.m_oOrders.IsEmpty();
}
