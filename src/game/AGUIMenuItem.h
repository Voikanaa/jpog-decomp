#pragma once

#include "pguicore/PGUIMenuTreeItem.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/strings/TCStringPool.h"

// An item of the game's menus, such as the park's build menu (SimJP.exe).
class AGUIMenuItem : public PGUIMenuTreeItem
{
public:
	// Our names.
	enum HintTypes : int
	{
		HINT_PARK,
		HINT_SITE_B, // in Site B's missions
		HINT_COUNT
	};
	enum ItemType : int
	{
		ITEM_MENU,    // only has the items below it
		ITEM_DIALOG,  // opens it
		ITEM_COMMAND, // a command, or an order for a unit
		ITEM_UNIT,    // builds it
		ITEM_LABEL    // a text
	};

	AGUIMenuItem(PGUIMenuTreeItemStyle* style, unsigned int state); // with empty values, as many as the style has
	// `command` is what the item does, and `hints` has one for each type. The values are what the item shows, such as a
	// text and a picture.
	AGUIMenuItem(PGUIMenuTreeItemStyle* style, Toshi::TPCString command, Toshi::TLString hint,
	             const PPropertyValue& value, ItemType type, unsigned int state);
	AGUIMenuItem(PGUIMenuTreeItemStyle* style, Toshi::TPCString command, Toshi::TLString* const hints,
	             const PPropertyValue& value, ItemType type, unsigned int state);
	AGUIMenuItem(PGUIMenuTreeItemStyle* style, Toshi::TPCString command, Toshi::TLString hint,
	             const PPropertyValue& value1, const PPropertyValue& value2, ItemType type, unsigned int state);
	AGUIMenuItem(PGUIMenuTreeItemStyle* style, Toshi::TPCString command, Toshi::TLString* const hints,
	             const PPropertyValue& value1, const PPropertyValue& value2, ItemType type, unsigned int state);
	~AGUIMenuItem() override;
	AGUIMenuItem* Clone() const override; // the items below are plain copies

	ItemType GetType() const;
	Toshi::TPCString GetCommand() const;
	Toshi::TLString GetHint() const;
	void SetHintType(HintTypes type);

	void AddItem(AGUIMenuItem* item);
	// Gives the item with this text, a new one if there is none.
	AGUIMenuItem* AddItem(const Toshi::TLString& text, ItemType type, unsigned int state);
	AGUIMenuItem* FindChildItem(const Toshi::TPCString& command, bool isRecursive); // or null

protected:
	AGUIMenuItem(const AGUIMenuItem& other);

private:
	Toshi::TPCString m_sCommand;
	Toshi::TLString m_aHints[HINT_COUNT];
	HintTypes m_eHintType;
	ItemType m_eType;
};

JPOG_ASSERT_SIZE(AGUIMenuItem, 0x44);
