#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/AGUICommands.h"
#include "toshi/gui/TGUIActionEvent.h"
#include "toshi/gui/TGUIInputContext.h"
#include "toshi/kernel/TEvent.h"

#include <memory>

class AGUIMenu;
class PGUIMenuTree;

// Gives the buttons of the screen the commands of the game's current state (SimJP.exe). A pop-up menu has the same
// commands, for a widget.
class AGUIInputContext : public Toshi::TGUIInputContext
{
public:
	AGUIInputContext();
	~AGUIInputContext() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void UpdateStatusDisplay() override;
	void FireWidgetAction(Toshi::TGUIWidget* widget, Toshi::TGUIWidgetAction* action) override;

	void Create(); // the pop-up menu, once there is a screen
	// The widget that shows what a button does, as one of the parameters of its style. `index` is the item of the
	// pop-up menu, from 0 to 3.
	void SetContextButton(int index, int doodad, Toshi::TGUIWidget* widget, int parameter);
	void RemoveContextButton(Toshi::TGUIWidget* widget);
	bool PopupContextMenu(Toshi::TGUIWidget* widget); // at the pointer; false if there is nothing to select

	static Toshi::TGUIWidgetAction* TSTDCALL AddWidgetAction(Toshi::TGUIWidget* widget, int doodad,
	                                                         AGUICommands::eSimJPCommandEnum command);

protected:
	void SetContextCommand(ContextCommandInfo& info, int command, const Toshi::TLString& label) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static bool TSTDCALL OnActionEvent(AGUIInputContext* context, PGUIMenuTree* menu, Toshi::TGUIActionEvent* event);

	std::unique_ptr<AGUIMenu> m_pMenu;
	bool m_bIsMenuOpen = false; // the commands stay the same meanwhile
	Toshi::TGUIWidget* m_pMenuWidget = nullptr;
	Toshi::TListener<AGUIInputContext, PGUIMenuTree, Toshi::TGUIActionEvent> m_oCloseListener;
};

JPOG_ASSERT_SIZE(AGUIInputContext, 0x48);
