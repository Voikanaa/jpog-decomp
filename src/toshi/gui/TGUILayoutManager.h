#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/gui/TGUIDeserialisable.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TCStringPool.h"

namespace Toshi
{

class TClass;
class TGUIInterface;
class TGUIWidget;

// Describes a class of layout managers (TGuiInterface.dll). TGUIInterface lists them.
class TGUILayoutInfo : public TNodeList<TGUILayoutInfo>::TNode
{
public:
	// The name is the class's, the label is for people.
	TGUILayoutInfo(const TPCString& name, const TPCString& label, TArray<TGUIPropertySpec*>* properties);
	TGUILayoutInfo(const TGUILayoutInfo& other);
	~TGUILayoutInfo();
	TGUILayoutInfo& operator=(const TGUILayoutInfo& other);

	const TPCString& GetLayoutName() const;
	const TPCString& GetLayoutLabel() const;
	const TClass* GetTClass() const;
	int GetPropertyCount() const;
	const TGUIPropertySpec* GetPropertyInfo(int index) const;

private:
	TPCString m_oName;
	TPCString m_oLabel;
	const TClass* m_pClass;
	TArray<TGUIPropertySpec*>* m_pProperties;
};

JPOG_ASSERT_SIZE(TGUILayoutInfo, 0x1C);

// Places the children of a widget (TGuiInterface.dll). The virtual order matches the original vtables
// (symbols/vtables.csv).
class TGUILayoutManager : public TGUIDeserialisable
{
public:
	enum Alignment : int // the values' names are ours
	{
		JUSTIFY_START, // left or top
		JUSTIFY_CENTER,
		JUSTIFY_END,
		JUSTIFY_COUNT,
	};

	TGUILayoutManager();
	~TGUILayoutManager() override;

	TClass& GetClass() const override;
	bool Deserialise(const PProperties* properties) override;
	bool Serialise(PProperties* properties) override;
	void SetInterface(TGUIInterface* interface_) override;
	TGUIInterface* GetInterface() const override;

protected:
	const TArray<TGUIPropertySpec*>* GetPropertyInfoSet() const override;
	const TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* GetPropertyInfoOrderedSet() const override;

public:
	virtual TGUILayoutManager* Clone() const = 0;
	virtual void DoPack(TGUIWidget* widget) const = 0;
	// Places the children and gives the size the widget needs for them.
	virtual void DoLayout(TGUIWidget* widget, int& width, int& height) const = 0;

	const TGUILayoutInfo* GetLayoutInfo() const;

	TGUI_DATA static TClass m_sClass;

protected:
	TGUILayoutManager(const TGUILayoutManager& other);

	TGUI_DATA static TArray<TGUIPropertySpec*>* ms_oPropertySet;
	TGUI_DATA static TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* ms_oPropertySetOrdered;

	TGUIInterface* m_pInterface = nullptr;
	const TGUILayoutInfo* m_pLayoutInfo = nullptr; // subclasses set it

private:
	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(TGUILayoutManager, 0xC);

} // namespace Toshi
