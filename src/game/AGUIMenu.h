#pragma once

#include "common/abi.h"
#include "game/AGUIMenuItem.h"
#include "pguicore/PGUIMenuTree.h"

class PProperties;

// The menus of the game, such as the park manager's (SimJP.exe). The files are BldMenu.ini, MngrMenu.ini and
// StrtMenu.ini in Data/GUI.
class AGUIMenu : public PGUIMenuTree
{
public:
	AGUIMenu();
	~AGUIMenu() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	// Adds the menus of a file to those that are there. False if there is something wrong with it.
	bool Load(const char* file, PGUIMenuTreeItemStyle* style, PGUIMenuTreeItemStyle* styleWithoutIcon);
	// Shows the names of those units whose types weren't known when the menu was loaded.
	void ResolveUnits();
	void RefreshHints(); // for the kind of mission
	AGUIMenuItem* FindItemByCommand(const Toshi::TPCString& command, bool isRecursive);

protected:
	// `menuName` is that of the whole menu, which the names of the texts begin with.
	bool LoadMenu(PProperties* properties, const Toshi::TPCString& menuName, PGUIMenuTreeItem* parent,
	              PGUIMenuTreeItemStyle* style, PGUIMenuTreeItemStyle* styleWithoutIcon);
	void ResolveUnits(AGUIMenuItem* parent);
	void RefreshHints(AGUIMenuItem* parent, AGUIMenuItem::HintTypes type);

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(AGUIMenu, 0x94);
