#pragma once

#include "game/AMenuState.h"
#include "game/AUnitOrders.h"
#include "toshi/kernel/containers/TManagedPtr.h"

class AUnitProxy;

// The menu of a unit's orders (SimJP.exe).
class AUnitOrdersState : public AMenuState
{
	JPOG_DECLARE_GAME_CLASS()

public:
	// The type is that of the orders in the menu: TYPE_ORDERS or TYPE_COMMAND.
	AUnitOrdersState(Toshi::TManagedPtr<AUnitProxy> unit, AUnitOrder::Type type);
	~AUnitOrdersState() override;

	bool OnUpdate(float deltaTime) override;
	void OnInsertion() override;
	void OnRemoval() override;
	void OnActivate() override;
	void OnDeactivate() override;
	void FlushUnitProxy() override;

protected:
	bool DoMenuPreCommand(AGUIMenuItem* item) override;
	void DoMenuCommand(AGUIMenuItem* item) override;
	void DoMenuChange(AGUIMenuItem* item) override;
	MenuPosition GetMenuPosition() override;
	void UpdateMenu(); // which orders the unit takes now

private:
	static bool TSTDCALL update_menu_item(PGUIMenuTreeItem* item, void* state);

	Toshi::TManagedPtr<AUnitProxy> m_pUnit;
};
