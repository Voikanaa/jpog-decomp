#pragma once

#include "common/abi.h"
#include "pguicore/PGUIItemData.h"

namespace Toshi
{
class TLString;
}
class PGUIMenuTreeItemStyle;

// An item of a PGUIMenuTree, with the menu that opens for it: the items below it (PGUICore.dll).
class PGUIMenuTreeItem : public PGUIItemData
{
public:
	using Callback = bool(TSTDCALL*)(PGUIMenuTreeItem* item, void* data);

	PGUIMenuTreeItem(PGUIMenuTreeItemStyle* style, int valueCount, unsigned int state);
	PGUIMenuTreeItem(PGUIMenuTreeItemStyle* style, const Toshi::TLString& text); // visible, but not enabled
	~PGUIMenuTreeItem() override;
	PGUIMenuTreeItem* Clone() const override; // with the items below

	PGUIMenuTreeItemStyle* GetStyle() const;
	void SetStyle(PGUIMenuTreeItemStyle* style);
	PGUIMenuTreeItem* GetParent() const;
	void SetParent(PGUIMenuTreeItem* parent);

	const Toshi::TNodeList<PGUIItemData>& GetChildren() const; // each a PGUIMenuTreeItem
	void AddItem(PGUIMenuTreeItem* item);
	PGUIMenuTreeItem* AddItem(const Toshi::TLString& text, unsigned int state); // returns the one there is already
	void RemoveItem(PGUIMenuTreeItem* item);
	void DeleteItem(PGUIMenuTreeItem* item);
	// These return null if there is none.
	PGUIMenuTreeItem* FindChildItem(int index);
	PGUIMenuTreeItem* FindChildItem(const Toshi::TLString& text, bool recursive);
	PGUIMenuTreeItem* ChooseNextItem(int direction); // the next in the same menu to select: 1 forward, -1 backward
	PGUIMenuTreeItem* ChooseChildItem();             // the first below it to select
	bool IsParentOf(PGUIMenuTreeItem* item) const;   // also if there are others between them

	// Calls `before` and `after` for every item below this one, before and after those below that. Each can be null.
	// `enter` says for an item, and first for this one, whether to look below it. The callbacks' results don't matter
	// otherwise.
	void RecurseTree(Callback before, Callback after, Callback enter, void* data);

protected:
	PGUIMenuTreeItem(const PGUIMenuTreeItem& other);

private:
	PGUIMenuTreeItemStyle* m_pStyle;
	PGUIMenuTreeItem* m_pParent = nullptr;
	Toshi::TNodeList<PGUIItemData> m_oChildren;
};

JPOG_ASSERT_SIZE(PGUIMenuTreeItem, 0x30);
