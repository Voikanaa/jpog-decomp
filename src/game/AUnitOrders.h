#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TCStringPool.h"

class AGUIMenuItem;
class JPOG_MULTIPLE_INHERITANCE AUnit;

// Something that the player can order a type of unit to do (SimJP.exe).
class AUnitOrder : public Toshi::TNodeList<AUnitOrder>::TNode
{
public:
	enum Type : int // our names
	{
		TYPE_ORDERS = 0x10, // in the orders menu
		// These four are in the command menu.
		TYPE_COMMAND = 0x20,      // also on the third button
		TYPE_COMMAND_4 = 0x22,    // on the fourth
		TYPE_COMMAND_LAST = 0x23, // on the second
		// On the buttons while the unit's dialog is there.
		TYPE_DIALOG_3 = 0x40,
		TYPE_DIALOG_4 = 0x42,
		TYPE_DIALOG_2 = 0x43
	};

	// The unit's functions. The name is the original's.
	struct Hack
	{
		using Function = bool (AUnit::*)(); // our name

		Function m_fnIsAllowed;
		Function m_fnExecute;
	};

	AUnitOrder(Type type, const Toshi::TPCString& name, const Toshi::TLString& label, Hack& functions);
	AUnitOrder(const AUnitOrder& other);
	~AUnitOrder();

	AUnitOrder& operator=(const AUnitOrder& other);

	Type GetType() const;
	Toshi::TPCString GetName() const;
	Toshi::TLString GetLabel() const;

	bool is_allowed(AUnit* unit) const; // the mission must allow it too
	bool execute(AUnit* unit) const;

private:
	Type m_eType;
	Toshi::TPCString m_sName;
	Toshi::TLString m_sLabel;
	Hack m_oFunctions;
};

JPOG_ASSERT_SIZE(AUnitOrder, 0x28);

class AUnitOrders;

namespace jpog
{
bool HasOrders(const AUnitOrders& orders);
}

// The orders of a type of unit and the menus with them.
class AUnitOrders
{
public:
	AUnitOrders();
	AUnitOrders(const AUnitOrders& other);
	AUnitOrders& operator=(const AUnitOrders&) = delete;
	~AUnitOrders(); // not the menus

	// The name is also that of the picture in the menu.
	void AddOrder(AUnitOrder::Type type, const Toshi::TPCString& name, const Toshi::TLString& label,
	              const Toshi::TLString& hint, AUnitOrder::Hack& functions);

	// The next one after `previous`, which can be null; null if there is none.
	const AUnitOrder* FindOrder(AUnitOrder::Type type, const AUnitOrder* previous) const;
	const AUnitOrder* FindOrder(const Toshi::TPCString& name, const AUnitOrder* previous) const;

	AGUIMenuItem* GetCommandMenu();
	AGUIMenuItem* GetOrderMenu(); // null without a command to open it

private:
	friend bool jpog::HasOrders(const AUnitOrders& orders);

	Toshi::TNodeList<AUnitOrder> m_oOrders;
	AGUIMenuItem* m_pCommandMenu;
	AGUIMenuItem* m_pOrderMenu;
};

JPOG_ASSERT_SIZE(AUnitOrders, 0x18);
