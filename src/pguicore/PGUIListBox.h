#pragma once

#include "pguicore/PGUIClass.h"
#include "pguicore/PGUIItemData.h"
#include "toshi/gui/TGUIActionEvent.h"
#include "toshi/gui/TGUIWidget.h"
#include "toshi/kernel/TEvent.h"

class PGUIListItem;
class PGUISliderBar;

// A list of items to choose from, in a row, a column or a grid (PGUICore.dll). It has widgets only for the items that
// fit into it, and moves the items through them.
class PGUIListBox : public Toshi::TGUIWidget
{
	PGUI_DECLARE_WIDGET(PGUIListBox)

public:
	enum ArrangeMode : int
	{
		ARRANGE_HORIZONTAL,
		ARRANGE_VERTICAL,
		ARRANGE_GRID,
	};
	// Which items the player can choose.
	enum SelectionMode : int
	{
		SELECTION_NONE,
		SELECTION_ENABLED,
		SELECTION_DISABLED,
		SELECTION_ANY,
	};
	enum State : unsigned int // our name
	{
		STATE_SCROLLABLE_BACKWARD = 0x20,
		STATE_SCROLLABLE_FORWARD = 0x40,
	};
	struct SelectionEvent // our name
	{
		PGUIItemData* m_pItem; // null for none
	};

	PGUIListBox* Clone() const override;
	bool ManagesChildren() const override;
	bool AcceptsFocus() const override;
	Toshi::TGUIWidget* AllowsFocus(Toshi::TGUIWidget* widget) override;
	void Pack() override;
	void Layout(short width, short height) override;

	// The items. The list box deletes those that are removed, but not those it still has at its end, as the original.
	void AddItem(PGUIItemData* item);
	void RemoveItem(PGUIItemData* item);
	void RemoveAllItems();
	Toshi::TNodeList<PGUIItemData>* GetItemData();
	PGUIItemData* GetSelectedItem();
	void SelectItem(PGUIItemData* item);
	void SelectItemAtPoint(int x, int y);
	void EnsureVisible(PGUIItemData* item);
	bool IsItemVisible(PGUIItemData* item);
	// Shows the items again after changes.
	void RefreshItemList();
	void DeleteItemList(); // the widgets, not the items

	// Makes it as large as its items, but at most `maxCount`.
	void SizeToFit(int maxCount);
	void SizeToFit(int rows, int columns);

	void SetOrientation(ArrangeMode mode);
	void SetOrientation(int mode);
	void SetSelectionMode(SelectionMode mode);
	SelectionMode GetSelectionMode() const;
	void SetHoverSelectMode(bool hoverSelect); // the pointer selects items without a button
	bool GetHoverSelectMode() const;
	// An item with a typical size. Without one the first widget's size is used.
	void SetBlankItem(PGUIItemData* item);
	PGUIItemData* GetBlankItem();
	void SetListItemStyle(const Toshi::TPCString& style);
	void SetListItemStyle(Toshi::TGUIStyle* style);
	Toshi::TGUIStyle* GetListItemStyle() const;
	void SetScrollBarStyle(const Toshi::TPCString& style);
	void SetScrollBarStyle(Toshi::TGUIStyle* style); // null for no scroll bar
	Toshi::TGUIStyle* GetScrollBarStyle() const;
	void SetScrollBarPosition(int position);
	void SetScrollBarPosition(Placement position);
	PGUISliderBar* GetScrollBar();      // or null
	PGUIListItem* GetFirstItemWidget(); // or null

	void SetScrollableBackward(bool scrollable);
	void SetScrollableForward(bool scrollable);
	bool IsScrollableBackward() const;
	bool IsScrollableForward() const;

	// The original has these inline only.
	Toshi::TEmitter<PGUIListBox, SelectionEvent>* GetSelectionEmitter() { return &m_oSelectionEmitter; }
	Toshi::TEmitter<PGUIListBox, Toshi::TGUIActionEvent>* GetActionEmitter() { return &m_oActionEmitter; }

	PGUI_DECLARE_PROPERTY(orientation)
	PGUI_DECLARE_PROPERTY(scrollbarpos)
	PGUI_DECLARE_PROPERTY(selectionmode)
	PGUI_DECLARE_PROPERTY(scrollbarstyle)
	PGUI_DECLARE_PROPERTY(listitemstyle)

protected:
	void NotifyFocusLost(Toshi::TGUIWidget* to, Toshi::TGUIWidget* from) override;
	void NotifyFocusGained(Toshi::TGUIWidget* to, Toshi::TGUIWidget* from) override;
	bool OnButtonPress(Toshi::TInputInterface::InputEvent* event, int action) override;
	bool OnButtonRepeat(Toshi::TInputInterface::InputEvent* event, int action) override;
	bool OnPointerMove(int x, int y) override;
	bool DeserialiseChildren(const PProperties* properties) override;
	bool SerialiseChildren(PProperties* properties) override;

	void HitSelectedItem(); // the player chose it
	bool DoButtonEvent(Toshi::TInputInterface::InputEvent* event, int action);
	bool Navigate(Toshi::TInputInterface::InputEvent* event, int step); // to the next items, or the ones before
	void GenerateItemList();                                            // makes and places the widgets
	Toshi::TGUIWidget* MakeNewItem();
	PGUIListItem* FindItemWidget(PGUIItemData* item); // null if it isn't visible
	PGUIItemData* FindWidgetItem(PGUIListItem* widget);
	// These don't refresh the widgets.
	void AddItemImpl(PGUIItemData* item);
	void RemoveItemImpl(PGUIItemData* item);
	void RemoveAllItemsImpl();
	void SelectItemImpl(PGUIItemData* item);
	void EnsureVisibleImpl(PGUIItemData* item);
	void SetFirstItem(PGUIItemData* item);

private:
	Toshi::TEmitter<PGUIListBox, SelectionEvent> m_oSelectionEmitter;
	Toshi::TEmitter<PGUIListBox, Toshi::TGUIActionEvent> m_oActionEmitter;
	ArrangeMode m_eArrangeMode = ARRANGE_VERTICAL;
	Placement m_eScrollBarPosition = PLACEMENT_BEFORE;
	Toshi::TGUIStyle* m_pScrollBarStyle = nullptr;
	Toshi::TGUIStyle* m_pListItemStyle = nullptr;
	PGUIItemData* m_pBlankItem = nullptr;
	PGUIItemData* m_pFirstItem = nullptr; // the first visible one
	PGUIItemData* m_pSelectedItem = nullptr;
	Toshi::TGUIWidget* m_pSelectedWidget = nullptr; // null if the selected item isn't visible
	Toshi::TNodeList<PGUIItemData> m_oItems;
	int m_iWidgetCount = 0;
	int m_iVisibleCount = 0;
	int m_iRows = 0;
	int m_iColumns = 0;
	int m_iFirstItemWidget = 0; // the number of children before the items: the scroll bar
	bool m_bHasScrollBar = false;
	bool m_bHoverSelect = false;
	SelectionMode m_eSelectionMode = SELECTION_ENABLED;
	int m_iItemWidth = 0;
	int m_iItemHeight = 0;
};

JPOG_ASSERT_SIZE(PGUIListBox, 0xF8);
