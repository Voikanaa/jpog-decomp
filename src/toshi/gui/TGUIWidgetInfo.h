#pragma once

#include "common/layout.h"
#include "toshi/gui/TGUIPropertySpec.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/containers/TSortedArray.h"
#include "toshi/kernel/strings/TCStringPool.h"

namespace Toshi
{

class TClass;

// Matches the states of a widget whose bits in the mask have the value.
struct TGUIStateRule
{
	unsigned int m_uiMask = 0;
	unsigned int m_uiValue = 0;
};

// A state of a widget that files can name, such as "enabled".
class TGUIStateVarInfo
{
public:
	// Orders by bit.
	struct Comparator
	{
		static int Compare(const TGUIStateVarInfo& a, const TGUIStateVarInfo& b)
		{
			return static_cast<int>(a.m_uiMask - b.m_uiMask);
		}
	};

	TPCString m_oName;
	unsigned int m_uiMask = 0;
};

// Describes a class of widgets (TGuiInterface.dll). TGUIInterface lists them.
class TGUIWidgetInfo : public TNodeList<TGUIWidgetInfo>::TNode
{
public:
	using StateVarSet = TSortedArray<TGUIStateVarInfo, TGUIStateVarInfo::Comparator>;

	TGUIWidgetInfo();
	TGUIWidgetInfo(const TGUIWidgetInfo& other);
	~TGUIWidgetInfo();
	TGUIWidgetInfo& operator=(const TGUIWidgetInfo& other);

	const TPCString& GetWidgetName() const;
	void SetWidgetName(const TPCString& name); // of the class
	const TPCString& GetWidgetLabel() const;
	void SetWidgetLabel(const TPCString& label); // for people
	const TClass* GetTClass() const;
	bool IsConcrete() const; // whether there can be widgets of just this class
	void SetConcrete(bool concrete);

	// The parts a style describes.
	int GetComponentCount() const;
	const TPCString& GetComponentName(int index) const;
	int GetComponentIndex(const TPCString& name) const; // -1 if there is none
	TArray<TPCString>& GetComponentNameSet();

	int GetStateVarCount() const;
	const TGUIStateVarInfo* GetStateVarInfo(int index) const;
	const TGUIStateVarInfo* GetStateVarInfo(const TPCString& name) const; // null if there is none
	unsigned int GetStateVarMask(const TPCString& name) const;            // 0 if there is none
	TSortedArray<TGUIStateVarInfo, TGUIStateVarInfo::Comparator>& GetStateVarSet();
	void AddStateVars(const TSortedArray<TGUIStateVarInfo, TGUIStateVarInfo::Comparator>& vars);
	// The rule in words, such as "enabled and not focused".
	TPCString GetStateExpression(unsigned int mask, unsigned int value) const;
	TPCString GetStateExpression(TGUIStateRule rule) const;

	unsigned int GetInputActions() const;
	void AddInputAction(unsigned int actions);
	int GetInstanceCount() const;
	void AddInstance();
	void DelInstance();

	void SetProperties(TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* properties);

protected:
	friend class TGUIStyle;
	friend class TGUIWidget;

	int GetPropertyCount() const;
	const TGUIPropertySpec* GetPropertyInfo(int index) const;
	const TGUIPropertySpec* GetPropertyInfo(const TPCString& name) const; // null if there is none

private:
	TPCString m_oName;
	TPCString m_oLabel;
	const TClass* m_pClass = nullptr;
	TArray<TPCString> m_oComponentNames;
	StateVarSet m_oStateVars;
	TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* m_pProperties = nullptr;
	unsigned int m_uiInputActions = 0;
	bool m_bConcrete = false;
	int m_iInstanceCount = 0; // the original leaves it undefined
};

JPOG_ASSERT_SIZE(TGUIStateVarInfo, 8);
JPOG_ASSERT_SIZE(TGUIWidgetInfo, 0x48);

} // namespace Toshi
