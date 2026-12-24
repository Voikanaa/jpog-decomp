#pragma once

#include "pguicore/PGUIPanel.h"
#include "pguicore/PGUIRowData.h"
#include "toshi/gui/TGUIRectangle.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/containers/TArray.h"

// A table of rows to choose from (PGUICore.dll). Its first children are the headers of the columns. A "stamp" widget
// for each column paints all its cells; the children after the headers are the stamps, or else copies of the headers.
class PGUITableBox : public PGUIPanel
{
	PGUI_DECLARE_WIDGET(PGUITableBox)

public:
	// Which rows the player can choose.
	enum SelectionMode : int
	{
		SELECTION_NONE,
		SELECTION_ENABLED,
		SELECTION_DISABLED,
		SELECTION_ANY,
	};
	enum State : unsigned int // our name
	{
		STATE_SCROLLABLE_BACKWARD = 0x40,
		STATE_SCROLLABLE_FORWARD = 0x80,
	};
	struct SelectionEvent // our name
	{
		PGUIRowData* m_pRow; // null for none
	};
	struct ActionEvent // likewise
	{
		PGUIRowData* m_pRow;
		int m_iColumn; // -1 if it wasn't the pointer
		int m_iAction; // 0 for the pointer, 2 for a button
	};

	PGUITableBox* Clone() const override;
	bool AcceptsFocus() const override;
	bool OnPaint(Toshi::TGUIDisplayContext* context) override;
	void Pack() override;
	void Layout(short width, short height) override;
	virtual void Flush(); // ends what Initialise starts

	void Initialise(); // when the columns are there
	// The rows. The table deletes those that are removed, but not those it still has at its end, as the original.
	void AddItem(PGUIRowData* row);
	void RemoveItem(PGUIRowData* row);
	void RemoveAllItems();
	Toshi::TNodeList<PGUIRowData>* GetItemData();
	PGUIRowData* GetSelectedItem();
	void SelectItem(PGUIRowData* row);
	void SelectItemAtPoint(int x, int y);
	bool FindItemAtPoint(int x, int y, PGUIRowData*& row, int& column);
	void EnsureVisible(PGUIRowData* row);
	bool IsItemVisible(PGUIRowData* row);
	// Works out again which rows are visible.
	void RefreshItemList();

	int GetColumnCount() const;
	void SetSelectionMode(SelectionMode mode);
	SelectionMode GetSelectionMode() const;
	void SetHoverSelectMode(bool hoverSelect); // the pointer selects rows without a button
	bool GetHoverSelectMode() const;
	void SetScrollableBackward(bool scrollable);
	void SetScrollableForward(bool scrollable);
	bool IsScrollableBackward() const;
	bool IsScrollableForward() const;

	// The original has these inline only.
	Toshi::TEmitter<PGUITableBox, SelectionEvent>* GetSelectionEmitter() { return &m_oSelectionEmitter; }
	Toshi::TEmitter<PGUITableBox, ActionEvent>* GetActionEmitter() { return &m_oActionEmitter; }

	PGUI_DECLARE_PROPERTY(columns)
	PGUI_DECLARE_PROPERTY(selectionmode)

protected:
	void NotifyFocusLost(Toshi::TGUIWidget* to, Toshi::TGUIWidget* from) override;
	void NotifyFocusGained(Toshi::TGUIWidget* to, Toshi::TGUIWidget* from) override;
	bool OnButtonPress(Toshi::TInputInterface::InputEvent* event, int action) override;
	bool OnButtonRepeat(Toshi::TInputInterface::InputEvent* event, int action) override;
	bool OnPointerMove(int x, int y) override;

	int UpdateWidgets(PGUIRowData* row); // sets the stamps for the row, and returns its height
	void UpdateWidgetWidths();           // from the headers
	bool DoButtonEvent(Toshi::TInputInterface::InputEvent* event, int action);
	bool Navigate(Toshi::TInputInterface::InputEvent* event, int step); // to the next row (1) or the one before (-1)
	void InsertStampWidgets();                                          // makes them children again
	void RemoveStampWidgets();                                          // takes them out of the children
	// These don't refresh the table.
	void AddItemImpl(PGUIRowData* row);
	void RemoveItemImpl(PGUIRowData* row);
	void RemoveAllItemsImpl();
	void SelectItemImpl(PGUIRowData* row);
	void EnsureVisibleImpl(PGUIRowData* row);
	void SetFirstItem(PGUIRowData* row);

private:
	Toshi::TEmitter<PGUITableBox, SelectionEvent> m_oSelectionEmitter;
	Toshi::TEmitter<PGUITableBox, ActionEvent> m_oActionEmitter;
	int m_iColumnCount = 0;
	Toshi::TNodeList<PGUIRowData> m_oRows;
	Toshi::TGUIWidget** m_apStamps = nullptr; // null before Initialise
	int* m_aiWidths = nullptr;                // likewise
	PGUIRowData* m_pFirstRow = nullptr;       // the first visible one
	PGUIRowData* m_pLastRow = nullptr;        // the last one; the original leaves it undefined
	PGUIRowData* m_pSelectedRow = nullptr;
	int m_iVisibleCount = 0;
	Orientation m_eOrientation = ORIENTATION_VERTICAL; // nothing changes it
	bool m_bHoverSelect = false;
	SelectionMode m_eSelectionMode = SELECTION_ENABLED;
	Toshi::TArray<Toshi::TGUIRectangle> m_oRowBoxes = Toshi::TArray<Toshi::TGUIRectangle>(10, 0); // visible rows
};

JPOG_ASSERT_SIZE(PGUITableBox, 0xEC);
