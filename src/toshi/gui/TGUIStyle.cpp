#include "toshi/gui/TGUIStyle.h"

#include "ppropertyparser/PProperties.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUIMemory.h"
#include "toshi/gui/TGUIWidget.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>

namespace Toshi
{

namespace
{

// A parameter as a property of the widgets with the style.
class StyleParameterSpec : public TGUIPropertySpec
{
public:
	explicit StyleParameterSpec(TGUIStyleParameterInfo* info)
	    : TGUIPropertySpec(TPCString(), PPropertyValue::TYPE_UNDEF, false, &TGUIStyle::m_sClass, 0), m_pInfo(info)
	{
	}
	StyleParameterSpec(const StyleParameterSpec&) = default;
	StyleParameterSpec& operator=(const StyleParameterSpec&) = delete;

	StyleParameterSpec* Clone() const override { return new StyleParameterSpec(*this); }
	void set(TGUIDeserialisable* object, const PPropertyValue& value) const override
	{
		static_cast<TGUIWidget*>(object)->Set_style_parameter(value, m_pInfo);
	}
	PPropertyValue get(const TGUIDeserialisable* object) const override
	{
		return static_cast<const TGUIWidget*>(object)->Get_style_parameter(m_pInfo);
	}
	bool validate(const TGUIDeserialisable*, const PPropertyValue&) const override { return true; }

private:
	TGUIStyleParameterInfo* m_pInfo;
};

TCString GetTitle(const TObject& object)
{
	return TCString(object.GetClass().GetName());
}

// Calls `function` for each component in each state of the root component.
template <class Function> void ForEachComponent(TGUIStyleRootComponent& root, Function function)
{
	const TNodeList<TGUIStyleState>& states = root.GetStates();
	for (TGUIStyleState* state = states.Begin(); state != states.End(); state = state->Next())
	{
		const TNodeList<TGUIComponent>& components = state->GetComponents();
		for (TGUIComponent* component = components.Begin(); component != components.End();
		     component = component->Next())
			function(*component);
	}
}

// The part of a widget's component that its style draws in.
TGUIRectangle GetInterior(const TGUIStyleRootComponent& root, const TGUIRectangle& box)
{
	TGUIRectangle interior;
	interior.iX = box.iX + root.GetMarginLeft();
	interior.iY = box.iY + root.GetMarginTop();
	interior.iWidth = box.iWidth - (root.GetMarginLeft() + root.GetMarginRight());
	interior.iHeight = box.iHeight - (root.GetMarginTop() + root.GetMarginBottom());
	return interior;
}

// Null for an unknown class. The original crashes for classes that aren't components, or are abstract.
TGUIComponent* CreateComponentOfClass(const TPCString& type)
{
	const TClass* componentClass = TClass::Find(type.GetCString().GetString(0), &TGUIComponent::m_sClass);
	return componentClass != nullptr ? static_cast<TGUIComponent*>(componentClass->CreateObject()) : nullptr;
}

} // namespace

// TGUIStyleState

TGUIStyleState::TGUIStyleState(const TGUIStateRule& rule) : m_oRule(rule)
{
}

TGUIStyleState::TGUIStyleState(const TGUIStyleState& other) : TNode(), m_oRule(other.m_oRule)
{
	const TNodeList<TGUIComponent>& components = other.m_oComponents;
	for (TGUIComponent* component = components.Begin(); component != components.End(); component = component->Next())
		AddComponent(component->Clone());
}

TGUIStyleState::~TGUIStyleState()
{
}

TGUIStyleState* TGUIStyleState::Clone() const
{
	return new TGUIStyleState(*this);
}

void TGUIStyleState::GetStateRule(TGUIStateRule& rule) const
{
	rule = m_oRule;
}

void TGUIStyleState::SetStateRule(const TGUIStateRule& rule)
{
	m_oRule = rule;
}

void TGUIStyleState::AddComponent(TGUIComponent* component)
{
	m_oComponents.InsertTail(component);
}

TNodeList<TGUIComponent>& TGUIStyleState::GetComponents()
{
	return m_oComponents;
}

// TGUIStyleRootComponent

TGUIStyleRootComponent::TGUIStyleRootComponent()
{
}

TGUIStyleRootComponent::~TGUIStyleRootComponent()
{
}

TGUIStyleRootComponent& TGUIStyleRootComponent::operator=(const TGUIStyleRootComponent& other)
{
	if (this == &other) // endless in the original
		return *this;
	m_iMarginLeft = other.m_iMarginLeft;
	m_iMarginRight = other.m_iMarginRight;
	m_iMarginTop = other.m_iMarginTop;
	m_iMarginBottom = other.m_iMarginBottom;
	for (TGUIStyleState* state = other.m_oStates.Begin(); state != other.m_oStates.End(); state = state->Next())
		AddState(state->Clone());
	return *this;
}

TNodeList<TGUIStyleState>& TGUIStyleRootComponent::GetStates()
{
	return m_oStates;
}

void TGUIStyleRootComponent::AddState(TGUIStyleState* state)
{
	m_oStates.InsertTail(state);
}

TGUIStyleState* TGUIStyleRootComponent::CreateState(const TGUIStateRule& rule)
{
	TGUIStyleState* state = FindState(rule);
	if (state == nullptr)
	{
		state = new TGUIStyleState(rule);
		AddState(state);
	}
	return state;
}

TGUIStyleState* TGUIStyleRootComponent::FindState(const TGUIStateRule& rule)
{
	for (TGUIStyleState* state = m_oStates.Begin(); state != m_oStates.End(); state = state->Next())
	{
		TGUIStateRule other;
		state->GetStateRule(other);
		if (other.m_uiMask == rule.m_uiMask && other.m_uiValue == rule.m_uiValue)
			return state;
	}
	return nullptr;
}

int TGUIStyleRootComponent::GetMarginLeft() const
{
	return m_iMarginLeft;
}

int TGUIStyleRootComponent::GetMarginRight() const
{
	return m_iMarginRight;
}

int TGUIStyleRootComponent::GetMarginTop() const
{
	return m_iMarginTop;
}

int TGUIStyleRootComponent::GetMarginBottom() const
{
	return m_iMarginBottom;
}

void TGUIStyleRootComponent::GetMargins(int& left, int& right, int& top, int& bottom)
{
	left = m_iMarginLeft;
	right = m_iMarginRight;
	top = m_iMarginTop;
	bottom = m_iMarginBottom;
}

void TGUIStyleRootComponent::SetMarginLeft(int margin)
{
	m_iMarginLeft = margin;
}

void TGUIStyleRootComponent::SetMarginRight(int margin)
{
	m_iMarginRight = margin;
}

void TGUIStyleRootComponent::SetMarginTop(int margin)
{
	m_iMarginTop = margin;
}

void TGUIStyleRootComponent::SetMarginBottom(int margin)
{
	m_iMarginBottom = margin;
}

void TGUIStyleRootComponent::SetMargins(int left, int right, int top, int bottom)
{
	m_iMarginLeft = left;
	m_iMarginRight = right;
	m_iMarginTop = top;
	m_iMarginBottom = bottom;
}

// TGUIStyleParameterInfo

TGUIStyleParameterInfo::TGUIStyleParameterInfo()
    : m_pType(PPropertyValue::TYPE_UNDEF), m_pPropertySpec(new StyleParameterSpec(this))
{
}

TGUIStyleParameterInfo::~TGUIStyleParameterInfo()
{
}

TGUIStyleParameterInfo& TGUIStyleParameterInfo::operator=(const TGUIStyleParameterInfo& other)
{
	SetName(other.m_oName);
	SetType(other.m_pType);
	m_iIndex = other.m_iIndex;
	return *this;
}

void TGUIStyleParameterInfo::SetName(const TPCString& name)
{
	m_oName = name;
	m_pPropertySpec->SetName(name);
}

void TGUIStyleParameterInfo::SetType(const TClass* type)
{
	m_pType = type;
	m_pPropertySpec->SetType(type);
}

// TGUIStyle

JPOG_DEFINE_CLASS_WITH_STATICS(TGUIStyle, TGUIDeserialisable)

TArray<TGUIPropertySpec*>* TGUIStyle::ms_oPropertySet = nullptr;
TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* TGUIStyle::ms_oPropertySetOrdered = nullptr;

TPCString TGUIStyle::str_type;
TPCString TGUIStyle::str_widget;
TPCString TGUIStyle::str_name;
TPCString TGUIStyle::str_widgetprop;
TPCString TGUIStyle::str_component;
TPCString TGUIStyle::str_state;
TPCString TGUIStyle::str_element;
TPCString TGUIStyle::str_param;
TPCString TGUIStyle::str_marginleft;
TPCString TGUIStyle::str_marginright;
TPCString TGUIStyle::str_margintop;
TPCString TGUIStyle::str_marginbottom;

void TGUIStyle::InitialiseStatic()
{
	TCStringPool* pool = TSystem::GetCStringPool();
	str_type = pool->Get("type");
	str_widget = pool->Get("widget");
	str_name = pool->Get("name");
	str_widgetprop = pool->Get("widgetprop");
	str_component = pool->Get("component");
	str_state = pool->Get("state");
	str_element = pool->Get("element");
	str_param = pool->Get("param");
	str_marginleft = pool->Get("marginleft");
	str_marginright = pool->Get("marginright");
	str_margintop = pool->Get("margintop");
	str_marginbottom = pool->Get("marginbottom");

	ms_oPropertySet = new PropertySet(4, 0);
	ms_oPropertySetOrdered = new OrderedPropertySet(4);
	using Set = void (TGUIStyle::*)(const PPropertyValue&);
	using Get = PPropertyValue (TGUIStyle::*)() const;
	const auto add = [](const TPCString& name, Set set, Get get, const TClass* type, bool autoInstall)
	{
		auto* spec = new TGUIPropertySpecSimple(name, static_cast<TGUIPropertySpecSimple::SetFunction>(set),
		                                        static_cast<TGUIPropertySpecSimple::GetFunction>(get), type,
		                                        autoInstall, &m_sClass, 0);
		ms_oPropertySet->Push(spec);
		ms_oPropertySetOrdered->Insert(spec);
	};
	// Deserialise and Serialise take care of the name.
	add(str_name, &TGUIStyle::Set_name_property, &TGUIStyle::Get_name_property, PPropertyValue::TYPE_TPCSTRING, false);
	add(str_marginleft, &TGUIStyle::Set_marginleft_property, &TGUIStyle::Get_marginleft_property,
	    PPropertyValue::TYPE_INT, true);
	add(str_marginright, &TGUIStyle::Set_marginright_property, &TGUIStyle::Get_marginright_property,
	    PPropertyValue::TYPE_INT, true);
	add(str_margintop, &TGUIStyle::Set_margintop_property, &TGUIStyle::Get_margintop_property, PPropertyValue::TYPE_INT,
	    true);
	add(str_marginbottom, &TGUIStyle::Set_marginbottom_property, &TGUIStyle::Get_marginbottom_property,
	    PPropertyValue::TYPE_INT, true);
}

void TGUIStyle::DeinitialiseStatic()
{
	for (int i = 0; i < ms_oPropertySet->GetNumElements(); ++i)
		delete (*ms_oPropertySet)[i];
	delete ms_oPropertySet;
	delete ms_oPropertySetOrdered;
	ms_oPropertySet = nullptr;
	ms_oPropertySetOrdered = nullptr;
}

TGUIStyle::TGUIStyle()
{
}

TGUIStyle::TGUIStyle(const TGUIStyle& other)
    : TGUIDeserialisable(other), TNode(), m_pInterface(other.m_pInterface),
      m_aRootComponents(new TGUIStyleRootComponent[static_cast<std::size_t>(other.m_pWidgetInfo->GetComponentCount())]),
      m_pWidgetInfo(other.m_pWidgetInfo), m_oName(other.m_oName), m_uiParameterCount(other.m_uiParameterCount),
      m_aParameters(new TGUIStyleParameterInfo[other.m_uiParameterCount]), m_iMarginTop(other.m_iMarginTop),
      m_iMarginBottom(other.m_iMarginBottom), m_iMarginLeft(other.m_iMarginLeft), m_iMarginRight(other.m_iMarginRight)
{
	for (int i = 0; i < m_uiParameterCount; ++i)
		m_aParameters[static_cast<std::size_t>(i)] = other.m_aParameters[static_cast<std::size_t>(i)];
	const auto& properties = other.m_oFixedWidgetProperties;
	for (auto* pair = properties.Begin(); pair != properties.End(); pair = pair->Next())
		m_oFixedWidgetProperties.InsertTail(
		    new TGUIPairNode<TPCString, PPropertyValue>(pair->m_oFirst, pair->m_oSecond));
	for (int i = 0; i < m_pWidgetInfo->GetComponentCount(); ++i)
		m_aRootComponents[static_cast<std::size_t>(i)] = other.m_aRootComponents[static_cast<std::size_t>(i)];
}

TGUIStyle::~TGUIStyle()
{
}

void* TGUIStyle::operator new(std::size_t size)
{
	return TGUINew(static_cast<unsigned int>(size));
}

void* TGUIStyle::operator new(std::size_t, void* place)
{
	return place;
}

void* TGUIStyle::operator new[](std::size_t size)
{
	return TGUINew(static_cast<unsigned int>(size));
}

void TGUIStyle::operator delete(void* memory)
{
	TGUIDelete(memory);
}

void TGUIStyle::operator delete[](void* memory)
{
	TGUIDelete(memory);
}

TGUIStyle* TGUIStyle::Clone() const
{
	return new TGUIStyle(*this);
}

void TGUIStyle::SetInterface(TGUIInterface* interface_)
{
	m_pInterface = interface_;
}

TGUIInterface* TGUIStyle::GetInterface() const
{
	return m_pInterface;
}

const TArray<TGUIPropertySpec*>* TGUIStyle::GetPropertyInfoSet() const
{
	return ms_oPropertySet;
}

const TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* TGUIStyle::GetPropertyInfoOrderedSet() const
{
	return ms_oPropertySetOrdered;
}

void TGUIStyle::Create(TGUIInterface* interface_, const TGUIWidgetInfo* widgetClass, const TPCString& name)
{
	m_pInterface = interface_;
	m_pWidgetInfo = widgetClass;
	m_oName = name;
	m_aRootComponents.reset(new TGUIStyleRootComponent[static_cast<std::size_t>(widgetClass->GetComponentCount())]);
}

const TPCString& TGUIStyle::GetName() const
{
	return m_oName;
}

void TGUIStyle::SetName(TPCString& name)
{
	m_oName = name;
}

const TGUIWidgetInfo* TGUIStyle::GetWidgetInfo() const
{
	return m_pWidgetInfo;
}

bool TGUIStyle::IsWidgetStyle(const TPCString& widgetClass) const
{
	return m_pWidgetInfo->GetWidgetName() == widgetClass;
}

TGUIWidget* TGUIStyle::CreateWidget()
{
	auto* widget = static_cast<TGUIWidget*>(m_pWidgetInfo->GetTClass()->CreateObject());
	widget->Create(GetInterface(), this, TPCString());
	return widget;
}

bool TGUIStyle::IsCompatibleWith(TGUIStyle* style)
{
	if (m_pWidgetInfo != style->m_pWidgetInfo || m_uiParameterCount != style->m_uiParameterCount)
		return false;
	for (int i = 0; i < m_uiParameterCount; ++i)
	{
		const TGUIStyleParameterInfo* own = GetParameterInfo(i);
		const TGUIStyleParameterInfo* other = style->GetParameterInfo(i);
		if (own->GetName() != other->GetName())
			return false;
		if (own->GetType() != PPropertyValue::TYPE_UNDEF && other->GetType() != PPropertyValue::TYPE_UNDEF &&
		    own->GetType() != other->GetType())
			return false;
	}
	return true;
}

bool TGUIStyle::IsCompatibleWith(TGUIWidget* widget)
{
	if (widget == nullptr)
		return false;
	if (widget->GetStyle() != nullptr)
		return IsCompatibleWith(widget->GetStyle());
	return m_pWidgetInfo == widget->GetWidgetInfo();
}

// Components and their states

TGUIStyleRootComponent& TGUIStyle::GetRootComponent(int component)
{
	return m_aRootComponents[static_cast<std::size_t>(component)];
}

TGUIStyleState* TGUIStyle::GetState(int component, unsigned int state) const
{
	const TNodeList<TGUIStyleState>& states = m_aRootComponents[static_cast<std::size_t>(component)].GetStates();
	for (TGUIStyleState* candidate = states.Begin(); candidate != states.End(); candidate = candidate->Next())
	{
		TGUIStateRule rule;
		candidate->GetStateRule(rule);
		if ((state & rule.m_uiMask) == rule.m_uiValue)
			return candidate;
	}
	return nullptr;
}

TGUIStyleState* TGUIStyle::GetState(const TPCString& component, unsigned int state) const
{
	const int index = m_pWidgetInfo->GetComponentIndex(component);
	return index >= 0 ? GetState(index, state) : nullptr;
}

TGUIComponent* TGUIStyle::CreateComponent(int component, const TPCString& type, TGUIStateRule rule)
{
	TGUIComponent* object = CreateComponentOfClass(type);
	if (object != nullptr)
		GetRootComponent(component).CreateState(rule)->AddComponent(object);
	return object;
}

TGUIComponent* TGUIStyle::CreateComponent(const TPCString& component, const TPCString& type, TGUIStateRule rule)
{
	// The original writes before its array for an unknown component.
	const int index = m_pWidgetInfo->GetComponentIndex(component);
	return index >= 0 ? CreateComponent(index, type, rule) : nullptr;
}

bool TGUIStyle::GetComponentPreferredSize(int component, PPropertyValue* values, int& width, int& height)
{
	bool known;
	return GetComponentPreferredSize(component, values, width, height, -1, -1, known);
}

bool TGUIStyle::GetComponentPreferredSize(int component, PPropertyValue* values, int& width, int& height,
                                          short maxWidth, short maxHeight, bool& known)
{
	width = 0;
	height = 0;
	known = true;
	TGUIStyleRootComponent& root = GetRootComponent(component);
	ForEachComponent(root,
	                 [&](const TGUIComponent& part)
	                 {
		                 int partWidth, partHeight;
		                 known &= part.GetPreferredSize(values, partWidth, partHeight, maxWidth, maxHeight);
		                 width = std::max(width, partWidth);
		                 height = std::max(height, partHeight);
	                 });
	width += root.GetMarginLeft() + root.GetMarginRight();
	height += root.GetMarginTop() + root.GetMarginBottom();
	return true;
}

bool TGUIStyle::IsReferencingTextureSection(const TGUITextureSection* section) const
{
	bool found = false;
	for (int i = 0; i < m_pWidgetInfo->GetComponentCount(); ++i)
		ForEachComponent(m_aRootComponents[static_cast<std::size_t>(i)], [&](const TGUIComponent& component)
		                 { found = found || component.IsReferencingTextureSection(section); });
	return found;
}

bool TGUIStyle::IsReferencingFont(const TGUIFont* font) const
{
	bool found = false;
	for (int i = 0; i < m_pWidgetInfo->GetComponentCount(); ++i)
		ForEachComponent(m_aRootComponents[static_cast<std::size_t>(i)],
		                 [&](const TGUIComponent& component) { found = found || component.IsReferencingFont(font); });
	return found;
}

bool TGUIStyle::HitTest(TGUIWidget*, int x, int y, unsigned int state, PPropertyValue*, TGUIComponentCache* caches)
{
	for (int i = 0; i < m_pWidgetInfo->GetComponentCount(); ++i)
	{
		if (GetState(i, state) == nullptr)
			continue;
		const TGUIRectangle box = GetInterior(GetRootComponent(i), caches[i].GetBBox());
		if (box.iX <= x && x < box.iX + box.iWidth && box.iY <= y && y < box.iY + box.iHeight)
			return true;
	}
	return false;
}

void TGUIStyle::Paint(TGUIDisplayContext* context, TGUIWidget*, unsigned int state, PPropertyValue* values,
                      TGUIComponentCache* caches)
{
	for (int i = 0; i < m_pWidgetInfo->GetComponentCount(); ++i)
	{
		TGUIStyleState* shown = GetState(i, state);
		if (shown == nullptr)
			continue;
		const TGUIRectangle box = GetInterior(GetRootComponent(i), caches[i].GetBBox());
		const TNodeList<TGUIComponent>& components = shown->GetComponents();
		for (TGUIComponent* component = components.Begin(); component != components.End();
		     component = component->Next())
			component->Paint(context, values, box, &caches[i]);
	}
}

// Parameters

int TGUIStyle::GetParameterCount() const
{
	return m_uiParameterCount;
}

bool TGUIStyle::SetParameterCount(int count)
{
	if (count == m_uiParameterCount)
		return true;
	if (count < 0 || count > MAX_PARAMETERS)
		return false;
	std::unique_ptr<TGUIStyleParameterInfo[]> parameters;
	if (count > 0)
		parameters.reset(new TGUIStyleParameterInfo[static_cast<std::size_t>(count)]);
	for (int i = 0; i < count; ++i)
	{
		const auto index = static_cast<std::size_t>(i);
		if (i < m_uiParameterCount)
			parameters[index] = m_aParameters[index];
		parameters[index].SetIndex(i);
	}
	m_aParameters = std::move(parameters);
	m_uiParameterCount = static_cast<unsigned char>(count);
	return true;
}

const TGUIStyleParameterInfo* TGUIStyle::GetParameterInfo(int index) const
{
	return &m_aParameters[static_cast<std::size_t>(index)];
}

const TGUIStyleParameterInfo* TGUIStyle::GetParameterInfo(const TPCString& name) const
{
	const int index = FindParameter(name);
	return index != -1 ? GetParameterInfo(index) : nullptr;
}

int TGUIStyle::FindParameter(const TPCString& name) const
{
	for (int i = 0; i < m_uiParameterCount; ++i)
	{
		if (GetParameterInfo(i)->GetName() == name)
			return i;
	}
	return -1;
}

int TGUIStyle::DeclareParameter(const TPCString& name, const TClass* type)
{
	int index = FindParameter(name);
	if (index == -1)
	{
		if (!SetParameterCount(m_uiParameterCount + 1))
			return -1;
		index = m_uiParameterCount - 1;
		m_aParameters[static_cast<std::size_t>(index)].SetName(name);
	}
	m_aParameters[static_cast<std::size_t>(index)].SetType(type);
	UpdateDependentWidgets();
	return index;
}

void TGUIStyle::UpdateDependentWidgets()
{
	const std::unique_ptr<TNodeList<TGUIInterface::TopLevelInfo>> widgets(m_pInterface->FindStyleReferences(this));
	for (auto* info = widgets->Begin(); info != widgets->End(); info = info->Next())
	{
		info->m_pWidget->NotifyStyleChanged();
		ApplyFixedWidgetProperties(info->m_pWidget);
	}
}

// Properties of the widgets

bool TGUIStyle::IsWidgetPropertyFixed(const TPCString& name) const
{
	return FindFixedWidgetPropertyPair(name) != nullptr;
}

PPropertyValue TGUIStyle::GetFixedWidgetProperty(const TPCString& name) const
{
	const auto* pair = FindFixedWidgetPropertyPair(name);
	return pair != nullptr ? pair->m_oSecond : PPropertyValue();
}

void TGUIStyle::SetFixedWidgetProperty(const TPCString& name, const PPropertyValue& value)
{
	auto* pair = FindFixedWidgetPropertyPair(name);
	if (pair != nullptr)
		pair->m_oSecond = value;
	else
		m_oFixedWidgetProperties.InsertTail(new TGUIPairNode<TPCString, PPropertyValue>(name, value));
	UpdateDependentWidgets();
}

void TGUIStyle::ReleaseFixedWidgetProperty(const TPCString& name)
{
	auto* pair = FindFixedWidgetPropertyPair(name);
	if (pair == nullptr)
		return;
	m_oFixedWidgetProperties.Remove(pair);
	delete pair;
}

void TGUIStyle::ApplyFixedWidgetProperties(TGUIWidget* widget)
{
	for (auto* pair = m_oFixedWidgetProperties.Begin(); pair != m_oFixedWidgetProperties.End(); pair = pair->Next())
		widget->SetProperty(pair->m_oFirst, pair->m_oSecond);
}

TGUIPairNode<TPCString, PPropertyValue>* TGUIStyle::FindFixedWidgetPropertyPair(const TPCString& name) const
{
	for (auto* pair = m_oFixedWidgetProperties.Begin(); pair != m_oFixedWidgetProperties.End(); pair = pair->Next())
	{
		if (pair->m_oFirst == name)
			return pair;
	}
	return nullptr;
}

// Reading

bool TGUIStyle::Deserialise(const PProperties* properties)
{
	const PPropertyValue* widget = GetRequiredProperty(properties, str_widget, PPropertyValue::TYPE_TPCSTRING);
	if (widget == nullptr)
		return false;
	const TGUIWidgetInfo* widgetClass = GetInterface()->FindWidgetClass(widget->GetTPCString());
	if (widgetClass == nullptr)
	{
		GetInterface()->Error(GetTitle(*this), TCString("Unknown widget class ") + widget->GetTPCString().GetCString());
		return false;
	}
	const PPropertyValue* nameValue = GetRequiredProperty(properties, str_name, PPropertyValue::TYPE_TPCSTRING);
	if (nameValue == nullptr)
		return false;
	const TPCString name = nameValue->GetTPCString();
	if (GetInterface()->FindStyleInstance(name) != nullptr)
	{
		GetInterface()->Error(GetTitle(*this),
		                      TCString("Duplicate style '") + name.GetCString() + "' defined; ignoring");
		return false;
	}

	Create(GetInterface(), widgetClass, name);
	if (!TGUIDeserialisable::Deserialise(properties))
		return false;

	// The parameters in their order; the elements that use them tell their types.
	const PPropertyValue* parameters = GetOptionalProperty(properties, str_param, PPropertyValue::TYPE_ARRAY);
	if (parameters != nullptr)
	{
		const TArray<PPropertyValue>& array = parameters->GetArray()->GetValues();
		for (int i = 0; i < array.GetNumElements(); ++i)
		{
			const PPropertyValue& parameter = array[i];
			if (parameter.IsType(PPropertyValue::TYPE_TPCSTRING))
				DeclareParameter(parameter.GetTPCString(), PPropertyValue::TYPE_UNDEF);
			else
				GetInterface()->Error(GetTitle(*this), TCString("Style '") + name.GetCString() +
				                                           "' has item in param list of wrong type");
		}
	}
	return DeserialiseRootComponents(properties) && DeserialiseWidgetProps(properties);
}

bool TGUIStyle::DeserialiseRootComponents(const PProperties* properties)
{
	for (int i = 0; i < m_pWidgetInfo->GetComponentCount(); ++i)
	{
		const PPropertyValue* value = GetOptionalProperty(properties, str_component, m_pWidgetInfo->GetComponentName(i),
		                                                  PPropertyValue::TYPE_PROPS);
		if (value == nullptr)
			continue;
		const PProperties* componentProperties = value->GetProperties();
		TGUIStyleRootComponent& component = GetRootComponent(i);
		if (const PPropertyValue* margin =
		        GetOptionalProperty(componentProperties, str_marginleft, PPropertyValue::TYPE_INT))
			component.SetMarginLeft(margin->GetInteger());
		if (const PPropertyValue* margin =
		        GetOptionalProperty(componentProperties, str_marginright, PPropertyValue::TYPE_INT))
			component.SetMarginRight(margin->GetInteger());
		if (const PPropertyValue* margin =
		        GetOptionalProperty(componentProperties, str_margintop, PPropertyValue::TYPE_INT))
			component.SetMarginTop(margin->GetInteger());
		if (const PPropertyValue* margin =
		        GetOptionalProperty(componentProperties, str_marginbottom, PPropertyValue::TYPE_INT))
			component.SetMarginBottom(margin->GetInteger());
		if (!DeserialiseStates(componentProperties, &component))
			return false;
	}
	return true;
}

bool TGUIStyle::DeserialiseStates(const PProperties* properties, TGUIStyleRootComponent* component)
{
	auto position = properties->Begin();
	while (const PProperties::PProperty* property = properties->FindProperty(str_state, position))
	{
		if (!property->GetValue()->IsType(PPropertyValue::TYPE_PROPS))
		{
			GetInterface()->Error(TCString("TGUIStyle: Incorrect type of 'state' property"));
			return false;
		}
		const PProperties* stateProperties = property->GetValue()->GetProperties();
		TGUIStateRule rule;
		for (int i = 0; i < m_pWidgetInfo->GetStateVarCount(); ++i)
		{
			const TGUIStateVarInfo* info = m_pWidgetInfo->GetStateVarInfo(i);
			const PPropertyValue* value =
			    GetOptionalProperty(stateProperties, info->m_oName, PPropertyValue::TYPE_BOOL);
			if (value == nullptr)
				continue;
			rule.m_uiMask |= info->m_uiMask;
			if (value->GetBoolean())
				rule.m_uiValue |= info->m_uiMask;
		}
		if (!DeserialiseComponents(stateProperties, component->CreateState(rule)->GetComponents()))
			return false;
	}
	return true;
}

bool TGUIStyle::DeserialiseComponents(const PProperties* properties, TNodeList<TGUIComponent>& components)
{
	auto position = properties->Begin();
	while (const PProperties::PProperty* property = properties->FindProperty(str_component, position))
	{
		if (!property->GetValue()->IsType(PPropertyValue::TYPE_PROPS))
		{
			GetInterface()->Error(TCString("TGUIStyle: Incorrect type of 'component' property"));
			return false;
		}
		const PProperties* componentProperties = property->GetValue()->GetProperties();
		const PPropertyValue* type = componentProperties->GetRequiredProperty(str_type, PPropertyValue::TYPE_TPCSTRING);
		if (type == nullptr)
		{
			GetInterface()->Error(TCString("TGUIStyle: Unspecified component class!"));
			return false;
		}
		TGUIComponent* component = CreateComponentOfClass(type->GetTPCString());
		if (component == nullptr)
		{
			GetInterface()->Error(TCString("TGUIStyle: Unknown component class '") + type->GetTPCString().GetCString() +
			                      "'");
			return false;
		}
		// One that is wrong has told so; the rest of it is still used.
		component->Deserialise(componentProperties, this);
		components.InsertTail(component);
	}
	return true;
}

bool TGUIStyle::DeserialiseWidgetProps(const PProperties* properties)
{
	const PPropertyValue* value = GetOptionalProperty(properties, str_widgetprop, PPropertyValue::TYPE_PROPS);
	if (value == nullptr)
		return true;
	const PProperties* widgetProperties = value->GetProperties();
	for (int i = 0; i < m_pWidgetInfo->GetPropertyCount(); ++i)
	{
		const TGUIPropertySpec* spec = m_pWidgetInfo->GetPropertyInfo(i);
		if (spec->IsEnumerated())
		{
			const PPropertyValue* name =
			    GetOptionalProperty(widgetProperties, spec->GetName(), PPropertyValue::TYPE_TPCSTRING);
			// The original gives its widgets -1 for an unknown name.
			if (name != nullptr && spec->GetEnumValue(name->GetTPCString()) >= 0)
				SetFixedWidgetProperty(spec->GetName(), PPropertyValue(spec->GetEnumValue(name->GetTPCString())));
		}
		else if (const PPropertyValue* property =
		             GetOptionalProperty(widgetProperties, spec->GetName(), spec->GetType()))
			SetFixedWidgetProperty(spec->GetName(), *property);
	}
	return true;
}

// Writing

bool TGUIStyle::Serialise(PProperties* properties)
{
	if (!TGUIDeserialisable::Serialise(properties))
		return false;
	properties->PutProperty(str_name, PPropertyValue(m_oName));
	properties->PutProperty(str_widget, PPropertyValue(m_pWidgetInfo->GetWidgetName()));
	if (m_uiParameterCount > 0)
	{
		auto* parameters = new PPropertyValueArray();
		for (int i = 0; i < m_uiParameterCount; ++i)
			parameters->GetValues().Push(PPropertyValue(GetParameterInfo(i)->GetName()));
		properties->PutProperty(str_param, PPropertyValue(parameters));
	}
	return SerialiseRootComponents(properties) && SerialiseWidgetProps(properties);
}

bool TGUIStyle::SerialiseRootComponents(PProperties* properties)
{
	const auto writeMargin = [](PProperties* set, const TPCString& name, int margin)
	{
		if (margin != 0)
			set->PutProperty(name, PPropertyValue(margin));
	};
	for (int i = 0; i < m_pWidgetInfo->GetComponentCount(); ++i)
	{
		TGUIStyleRootComponent& component = GetRootComponent(i);
		if (component.GetStates().Count() == 0)
			continue;
		auto* componentProperties = new PProperties();
		properties->PutProperty(str_component, m_pWidgetInfo->GetComponentName(i), PPropertyValue(componentProperties));
		writeMargin(componentProperties, str_marginleft, component.GetMarginLeft());
		writeMargin(componentProperties, str_marginright, component.GetMarginRight());
		writeMargin(componentProperties, str_margintop, component.GetMarginTop());
		writeMargin(componentProperties, str_marginbottom, component.GetMarginBottom());
		SerialiseStates(componentProperties, &component);
	}
	return true;
}

bool TGUIStyle::SerialiseStates(PProperties* properties, TGUIStyleRootComponent* component)
{
	const TNodeList<TGUIStyleState>& states = component->GetStates();
	for (TGUIStyleState* state = states.Begin(); state != states.End(); state = state->Next())
	{
		if (state->GetComponents().Count() == 0)
			continue;
		auto* stateProperties = new PProperties();
		properties->PutProperty(str_state, PPropertyValue(stateProperties));
		TGUIStateRule rule;
		state->GetStateRule(rule);
		for (int i = 0; i < m_pWidgetInfo->GetStateVarCount(); ++i)
		{
			const TGUIStateVarInfo* info = m_pWidgetInfo->GetStateVarInfo(i);
			if ((rule.m_uiMask & info->m_uiMask) != 0)
				stateProperties->PutProperty(info->m_oName, PPropertyValue((rule.m_uiValue & info->m_uiMask) != 0));
		}
		SerialiseComponents(stateProperties, state->GetComponents());
	}
	return true;
}

bool TGUIStyle::SerialiseComponents(PProperties* properties, TNodeList<TGUIComponent>& components)
{
	for (TGUIComponent* component = components.Begin(); component != components.End(); component = component->Next())
	{
		auto* componentProperties = new PProperties();
		properties->PutProperty(str_component, PPropertyValue(componentProperties));
		component->Serialise(componentProperties, this);
	}
	return true;
}

bool TGUIStyle::SerialiseWidgetProps(PProperties* properties)
{
	if (m_oFixedWidgetProperties.Count() == 0)
		return true;
	auto* widgetProperties = new PProperties();
	properties->PutProperty(str_widgetprop, PPropertyValue(widgetProperties));
	for (auto* pair = m_oFixedWidgetProperties.Begin(); pair != m_oFixedWidgetProperties.End(); pair = pair->Next())
	{
		// The original crashes for a property the class of widgets doesn't have.
		const TGUIPropertySpec* spec = m_pWidgetInfo->GetPropertyInfo(pair->m_oFirst);
		if (spec != nullptr && spec->IsEnumerated())
			widgetProperties->PutProperty(pair->m_oFirst,
			                              PPropertyValue(spec->GetEnumName(pair->m_oSecond.GetInteger())));
		else
			widgetProperties->PutProperty(pair->m_oFirst, pair->m_oSecond);
	}
	return true;
}

// Margins and the style's own properties

int TGUIStyle::GetMarginLeft() const
{
	return m_iMarginLeft;
}

int TGUIStyle::GetMarginRight() const
{
	return m_iMarginRight;
}

int TGUIStyle::GetMarginTop() const
{
	return m_iMarginTop;
}

int TGUIStyle::GetMarginBottom() const
{
	return m_iMarginBottom;
}

void TGUIStyle::GetMargins(int& left, int& right, int& top, int& bottom)
{
	left = m_iMarginLeft;
	right = m_iMarginRight;
	top = m_iMarginTop;
	bottom = m_iMarginBottom;
}

void TGUIStyle::SetMarginLeft(int margin)
{
	m_iMarginLeft = static_cast<short>(margin);
}

void TGUIStyle::SetMarginRight(int margin)
{
	m_iMarginRight = static_cast<short>(margin);
}

void TGUIStyle::SetMarginTop(int margin)
{
	m_iMarginTop = static_cast<short>(margin);
}

void TGUIStyle::SetMarginBottom(int margin)
{
	m_iMarginBottom = static_cast<short>(margin);
}

void TGUIStyle::SetMargins(int left, int right, int top, int bottom)
{
	SetMarginLeft(left);
	SetMarginRight(right);
	SetMarginTop(top);
	SetMarginBottom(bottom);
}

PPropertyValue TGUIStyle::Get_name_property() const
{
	return PPropertyValue(m_oName);
}

void TGUIStyle::Set_name_property(const PPropertyValue& value)
{
	m_oName = value.GetTPCString();
}

bool TGUIStyle::Val_name_property() const
{
	return true;
}

PPropertyValue TGUIStyle::Get_marginleft_property() const
{
	return PPropertyValue(GetMarginLeft());
}

void TGUIStyle::Set_marginleft_property(const PPropertyValue& value)
{
	SetMarginLeft(value.GetInteger());
}

bool TGUIStyle::Val_marginleft_property(const PPropertyValue& value)
{
	return value.CanBeType(PPropertyValue::TYPE_INT) && value.GetInteger() >= 0;
}

PPropertyValue TGUIStyle::Get_marginright_property() const
{
	return PPropertyValue(GetMarginRight());
}

void TGUIStyle::Set_marginright_property(const PPropertyValue& value)
{
	SetMarginRight(value.GetInteger());
}

bool TGUIStyle::Val_marginright_property(const PPropertyValue& value)
{
	return value.CanBeType(PPropertyValue::TYPE_INT) && value.GetInteger() >= 0;
}

PPropertyValue TGUIStyle::Get_margintop_property() const
{
	return PPropertyValue(GetMarginTop());
}

void TGUIStyle::Set_margintop_property(const PPropertyValue& value)
{
	SetMarginTop(value.GetInteger());
}

bool TGUIStyle::Val_margintop_property(const PPropertyValue& value)
{
	return value.CanBeType(PPropertyValue::TYPE_INT) && value.GetInteger() >= 0;
}

PPropertyValue TGUIStyle::Get_marginbottom_property() const
{
	return PPropertyValue(GetMarginBottom());
}

void TGUIStyle::Set_marginbottom_property(const PPropertyValue& value)
{
	SetMarginBottom(value.GetInteger());
}

bool TGUIStyle::Val_marginbottom_property(const PPropertyValue& value)
{
	return value.CanBeType(PPropertyValue::TYPE_INT) && value.GetInteger() >= 0;
}

} // namespace Toshi
