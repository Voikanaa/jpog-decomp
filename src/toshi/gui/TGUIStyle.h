#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/gui/TGUIComponent.h"
#include "toshi/gui/TGUIDeserialisable.h"
#include "toshi/gui/TGUIWidgetInfo.h"
#include "toshi/kernel/containers/TNodeList.h"

#include <cstddef>
#include <memory>

class PProperties;

namespace Toshi
{

class TGUIDisplayContext;
class TGUIFont;
class TGUIInterface;
class TGUITextureSection;
class TGUIWidget;

// How a part of a widget looks in some of its states: the components that draw it (TGuiInterface.dll).
class TGUIStyleState : public TNodeList<TGUIStyleState>::TNode
{
public:
	explicit TGUIStyleState(const TGUIStateRule& rule);
	TGUIStyleState(const TGUIStyleState& other); // with copies of the components
	~TGUIStyleState();
	TGUIStyleState& operator=(const TGUIStyleState&) = delete;

	TGUIStyleState* Clone() const;
	void GetStateRule(TGUIStateRule& rule) const;
	void SetStateRule(const TGUIStateRule& rule);
	void AddComponent(TGUIComponent* component); // owns it
	TNodeList<TGUIComponent>& GetComponents();

private:
	TGUIStateRule m_oRule;
	TNodeList<TGUIComponent> m_oComponents;
};

JPOG_ASSERT_SIZE(TGUIStyleState, 0x24);

// How a part of a widget looks.
class TGUIStyleRootComponent
{
public:
	TGUIStyleRootComponent();
	~TGUIStyleRootComponent();
	TGUIStyleRootComponent(const TGUIStyleRootComponent&) = delete;
	TGUIStyleRootComponent& operator=(const TGUIStyleRootComponent& other); // adds copies of the states

	TNodeList<TGUIStyleState>& GetStates();
	void AddState(TGUIStyleState* state);                   // owns it
	TGUIStyleState* CreateState(const TGUIStateRule& rule); // or the one that has the rule
	TGUIStyleState* FindState(const TGUIStateRule& rule);   // null if there is none

	int GetMarginLeft() const;
	int GetMarginRight() const;
	int GetMarginTop() const;
	int GetMarginBottom() const;
	void GetMargins(int& left, int& right, int& top, int& bottom);
	void SetMarginLeft(int margin);
	void SetMarginRight(int margin);
	void SetMarginTop(int margin);
	void SetMarginBottom(int margin);
	void SetMargins(int left, int right, int top, int bottom);

private:
	TNodeList<TGUIStyleState> m_oStates;
	int m_iMarginLeft = 0;
	int m_iMarginRight = 0;
	int m_iMarginTop = 0;
	int m_iMarginBottom = 0;
};

JPOG_ASSERT_SIZE(TGUIStyleRootComponent, 0x20);

// Something each widget with the style chooses for itself, such as a text. It is also a property of those widgets.
// The original's functions are inline.
class TGUIStyleParameterInfo
{
public:
	TGUIStyleParameterInfo();
	virtual ~TGUIStyleParameterInfo();
	TGUIStyleParameterInfo(const TGUIStyleParameterInfo&) = delete;
	TGUIStyleParameterInfo& operator=(const TGUIStyleParameterInfo& other);

	const TPCString& GetName() const { return m_oName; }
	void SetName(const TPCString& name);
	const TClass* GetType() const { return m_pType; }
	void SetType(const TClass* type);
	int GetIndex() const { return m_iIndex; }
	void SetIndex(int index) { m_iIndex = index; }
	const TGUIPropertySpec* GetPropertySpec() const { return m_pPropertySpec.get(); }

private:
	TPCString m_oName;
	const TClass* m_pType; // TYPE_UNDEF until an element uses it
	int m_iIndex = -1;
	std::unique_ptr<TGUIPropertySpec> m_pPropertySpec;
};

JPOG_ASSERT_SIZE(TGUIStyleParameterInfo, 0x14);

// The original has it inline only.
template <class First, class Second> struct TGUIPairNode : public TNodeList<TGUIPairNode<First, Second>>::TNode
{
	TGUIPairNode(const First& first, const Second& second) : m_oFirst(first), m_oSecond(second) {}

	First m_oFirst;
	Second m_oSecond;
};

// How widgets of a class look (TGuiInterface.dll). The virtual order matches the original vtables
// (symbols/vtables.csv).
class TGUIStyle : public TGUIDeserialisable, public TNodeList<TGUIStyle>::TNode
{
public:
	static constexpr int MAX_PARAMETERS = 16;

	TGUIStyle();
	~TGUIStyle() override;

	static void* TSTDCALL operator new(std::size_t size);
	static void* TSTDCALL operator new(std::size_t size, void* place);
	static void* TSTDCALL operator new[](std::size_t size);
	static void TSTDCALL operator delete(void* memory);
	static void TSTDCALL operator delete[](void* memory);

	TClass& GetClass() const override;
	bool Deserialise(const PProperties* properties) override;
	bool Serialise(PProperties* properties) override;
	void SetInterface(TGUIInterface* interface_) override;
	TGUIInterface* GetInterface() const override;

protected:
	const TArray<TGUIPropertySpec*>* GetPropertyInfoSet() const override;
	const TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* GetPropertyInfoOrderedSet() const override;

public:
	virtual TGUIStyle* Clone() const;

	void Create(TGUIInterface* interface_, const TGUIWidgetInfo* widgetClass, const TPCString& name);
	const TPCString& GetName() const;
	void SetName(TPCString& name);
	const TGUIWidgetInfo* GetWidgetInfo() const;
	bool IsWidgetStyle(const TPCString& widgetClass) const;
	TGUIWidget* CreateWidget(); // with the style
	// Whether widgets can change from one to the other and keep their parameters.
	bool IsCompatibleWith(TGUIStyle* style);
	bool IsCompatibleWith(TGUIWidget* widget);

	// `component` is one of the widget class's.
	TGUIStyleRootComponent& GetRootComponent(int component);
	// The first whose rule the state fits, or null.
	TGUIStyleState* GetState(int component, unsigned int state) const;
	TGUIStyleState* GetState(const TPCString& component, unsigned int state) const;
	// `type` is the name of a class of components. Null if there is none.
	TGUIComponent* CreateComponent(int component, const TPCString& type, TGUIStateRule rule);
	TGUIComponent* CreateComponent(const TPCString& component, const TPCString& type, TGUIStateRule rule);
	// Large enough for all states.
	bool GetComponentPreferredSize(int component, PPropertyValue* values, int& width, int& height);
	// -1 for no maximum. `known` is false if a component's size depends on one that isn't there.
	bool GetComponentPreferredSize(int component, PPropertyValue* values, int& width, int& height, short maxWidth,
	                               short maxHeight, bool& known);
	bool IsReferencingTextureSection(const TGUITextureSection* section) const;
	bool IsReferencingFont(const TGUIFont* font) const;

	int GetParameterCount() const;
	bool SetParameterCount(int count); // false if there can't be that many
	const TGUIStyleParameterInfo* GetParameterInfo(int index) const;
	const TGUIStyleParameterInfo* GetParameterInfo(const TPCString& name) const; // null if there is none
	int FindParameter(const TPCString& name) const;                              // -1 if there is none
	// Adds the parameter or changes its type. Returns its index, or -1 if there are too many.
	int DeclareParameter(const TPCString& name, const TClass* type);

	// Properties the style sets for its widgets.
	bool IsWidgetPropertyFixed(const TPCString& name) const;
	PPropertyValue GetFixedWidgetProperty(const TPCString& name) const; // undefined if it isn't fixed
	void SetFixedWidgetProperty(const TPCString& name, const PPropertyValue& value);
	void ReleaseFixedWidgetProperty(const TPCString& name);
	void ApplyFixedWidgetProperties(TGUIWidget* widget);

	// For a widget in the state; `caches` has one for each of its components.
	bool HitTest(TGUIWidget* widget, int x, int y, unsigned int state, PPropertyValue* values,
	             TGUIComponentCache* caches);
	void Paint(TGUIDisplayContext* context, TGUIWidget* widget, unsigned int state, PPropertyValue* values,
	           TGUIComponentCache* caches);

	bool DeserialiseComponents(const PProperties* properties, TNodeList<TGUIComponent>& components);
	bool SerialiseComponents(PProperties* properties, TNodeList<TGUIComponent>& components);

	// Around a widget's children.
	int GetMarginLeft() const;
	int GetMarginRight() const;
	int GetMarginTop() const;
	int GetMarginBottom() const;
	void GetMargins(int& left, int& right, int& top, int& bottom);
	void SetMarginLeft(int margin);
	void SetMarginRight(int margin);
	void SetMarginTop(int margin);
	void SetMarginBottom(int margin);
	void SetMargins(int left, int right, int top, int bottom);

	// The style's own properties.
	PPropertyValue Get_name_property() const;
	void Set_name_property(const PPropertyValue& value);
	bool Val_name_property() const;
	PPropertyValue Get_marginleft_property() const;
	void Set_marginleft_property(const PPropertyValue& value);
	bool Val_marginleft_property(const PPropertyValue& value);
	PPropertyValue Get_marginright_property() const;
	void Set_marginright_property(const PPropertyValue& value);
	bool Val_marginright_property(const PPropertyValue& value);
	PPropertyValue Get_margintop_property() const;
	void Set_margintop_property(const PPropertyValue& value);
	bool Val_margintop_property(const PPropertyValue& value);
	PPropertyValue Get_marginbottom_property() const;
	void Set_marginbottom_property(const PPropertyValue& value);
	bool Val_marginbottom_property(const PPropertyValue& value);

	TGUI_DATA static TClass m_sClass;

protected:
	TGUIStyle(const TGUIStyle& other);

	TGUIPairNode<TPCString, PPropertyValue>* FindFixedWidgetPropertyPair(const TPCString& name) const;
	void UpdateDependentWidgets();

	TGUI_DATA static TArray<TGUIPropertySpec*>* ms_oPropertySet;
	TGUI_DATA static TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* ms_oPropertySetOrdered;

private:
	bool DeserialiseRootComponents(const PProperties* properties);
	bool DeserialiseStates(const PProperties* properties, TGUIStyleRootComponent* component);
	bool DeserialiseWidgetProps(const PProperties* properties);
	bool SerialiseRootComponents(PProperties* properties);
	bool SerialiseStates(PProperties* properties, TGUIStyleRootComponent* component);
	bool SerialiseWidgetProps(PProperties* properties);

	static TObject* TSTDCALL CreateObject();
	static TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	TGUI_DATA static TPCString str_type;
	TGUI_DATA static TPCString str_widget;
	TGUI_DATA static TPCString str_name;
	TGUI_DATA static TPCString str_widgetprop;
	TGUI_DATA static TPCString str_component;
	TGUI_DATA static TPCString str_state;
	TGUI_DATA static TPCString str_element;
	TGUI_DATA static TPCString str_param;
	TGUI_DATA static TPCString str_marginleft;
	TGUI_DATA static TPCString str_marginright;
	TGUI_DATA static TPCString str_margintop;
	TGUI_DATA static TPCString str_marginbottom;

	TGUIInterface* m_pInterface = nullptr;
	std::unique_ptr<TGUIStyleRootComponent[]> m_aRootComponents;
	const TGUIWidgetInfo* m_pWidgetInfo = nullptr;
	TPCString m_oName;
	unsigned char m_uiParameterCount = 0;
	std::unique_ptr<TGUIStyleParameterInfo[]> m_aParameters;
	mutable TNodeList<TGUIPairNode<TPCString, PPropertyValue>> m_oFixedWidgetProperties;
	int m_iUnused = 0;
	short m_iMarginTop = 0;
	short m_iMarginBottom = 0;
	short m_iMarginLeft = 0;
	short m_iMarginRight = 0;
};

JPOG_ASSERT_SIZE(TGUIStyle, 0x44);

} // namespace Toshi
