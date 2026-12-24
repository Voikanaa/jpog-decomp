#pragma once

#include "pguicore/PGUIClass.h"
#include "toshi/gui/TGUIWidget.h"

class PGUIItemData;

// Shows an item of a PGUIListBox (PGUICore.dll).
class PGUIListItem : public Toshi::TGUIWidget
{
	PGUI_DECLARE_WIDGET(PGUIListItem)

public:
	PGUIListItem* Clone() const override;
	bool AcceptsFocus() const override;
	void Pack() override;
	void Layout(short width, short height) override;

	void SetIndex(int index);
	int GetIndex() const; // among the visible ones, -1 for none
	void SetData(PGUIItemData* item);

private:
	// The original leaves these undefined until the list box shows an item.
	PGUIItemData* m_pItem = nullptr;
	int m_iIndex = -1;
};

JPOG_ASSERT_SIZE(PGUIListItem, 0x94);
