#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "toshi/gui/TGUIWidget.h"
#include "toshi/kernel/containers/TMap.h"

namespace Toshi
{

// A widget that knows which of its descendants gets the focus, and where the focus goes from there
// (TGuiInterface.dll). The virtual order matches the original vtables (symbols/vtables.csv).
class TGUIWindow : public TGUIWidget
{
public:
	TGUIWindow();
	~TGUIWindow() override;

	TClass& GetClass() const override;
	bool Deserialise(const PProperties* properties) override;
	bool Serialise(PProperties* properties) override;

protected:
	const TArray<TGUIPropertySpec*>* GetPropertyInfoSet() const override;
	const TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* GetPropertyInfoOrderedSet() const override;

public:
	bool AcceptsFocus() const override;

protected:
	void NotifyDescendantRemoval(TGUIWidget* widget) override;
	void NotifyFocusLost(TGUIWidget* to, TGUIWidget* from) override;
	void NotifyFocusGained(TGUIWidget* to, TGUIWidget* from) override;
	void NotifyParentChange(TGUIWidget* parent) override;

public:
	// Where the focus goes when the window gets it: where it was, or to the default, or close to that. The window
	// itself if there is nothing.
	virtual TGUIWidget* GetAutoFocus();

	static const TGUIWidgetInfo* TSTDCALL GetStaticWidgetInfo();
	TGUIWidget* GetDefaultFocus() const;
	void SetDefaultFocus(TGUIWidget* widget);
	TGUIWidget* GetFocusNeighbour(TGUIWidget* widget, NeighbourDirection direction) const; // null if there is none
	void SetFocusNeighbour(TGUIWidget* widget, NeighbourDirection direction, TGUIWidget* neighbour);
	// The first neighbour's neighbour that can have the focus, or null.
	TGUIWidget* FindFocusNeighbour(TGUIWidget* widget, NeighbourDirection direction) const;

	PPropertyValue Get_default_focus_property() const;
	void Set_default_focus_property(const PPropertyValue& value);
	bool Val_default_focus_property(const PPropertyValue& value);

	TGUI_DATA static TClass m_sClass;

protected:
	TGUIWindow(const TGUIWindow& other);

	bool DeserialiseFocusMap(const PProperties* properties);
	bool DeserialiseStateSlaves(const PProperties* properties);
	bool SerialiseFocusMap(PProperties* properties);

	TGUI_DATA static TGUIWidgetInfo* ms_widget_info;
	TGUI_DATA static TArray<TGUIPropertySpec*>* ms_oPropertySet;
	TGUI_DATA static TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* ms_oPropertySetOrdered;

private:
	struct Neighbour // our name
	{
		struct Comparator
		{
			static int Compare(const Neighbour& a, const Neighbour& b);
		};

		TGUIWidget* m_pWidget = nullptr;
		NeighbourDirection m_eDirection = NEIGHBOUR_UP;
	};
	using FocusMap = TMap<Neighbour, TGUIWidget*, Neighbour::Comparator>;

	static bool TSTDCALL clone_stateslaves_callback(TGUIWidget* widget, void* window);
	static bool TSTDCALL serialise_stateslaves_callback(TGUIWidget* widget, void* properties);

	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TGUIWidget* m_pDefaultFocus = nullptr;
	TGUIWidget* m_pLastFocus = nullptr;
	FocusMap m_oFocusMap = FocusMap(10);
};

JPOG_ASSERT_SIZE(TGUIWindow, 0xA4);

} // namespace Toshi
