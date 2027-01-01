#include "toshi/gui/TGUIWidget.h"

#include "ppropertyparser/PProperties.h"
#include "toshi/gui/TGUIDisplayContext.h"
#include "toshi/gui/TGUIInputContext.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/gui/TGUIMemory.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/gui/TGUIStyle.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/gui/TGUIWindow.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>

namespace Toshi
{

JPOG_DEFINE_CLASS_COMMON(TGUIWidget, TGUIDeserialisable)

const char* const TGUIWidget::ms_paSizeModeNames[] = {"fixed", "preferred", "free"};
const char* const TGUIWidget::ms_paPlaceModeNames[] = {"fixed", "managed"};
const char* const TGUIWidget::ms_paOrientationNames[] = {"horizontal", "vertical"};
const char* const TGUIWidget::ms_paPlacementNames[] = {"before", "after"};
TPCString* TGUIWidget::ms_paDirectionName = nullptr;
TGUIWidgetInfo* TGUIWidget::ms_widget_info = nullptr;
TArray<TGUIPropertySpec*>* TGUIWidget::ms_oPropertySet = nullptr;
TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* TGUIWidget::ms_oPropertySetOrdered = nullptr;

namespace
{

TPCString g_oWidget;
TPCString g_oName;
TPCString g_oStyle;
TPCString g_oType;
TPCString g_oLayout;
TPCString g_oWidth;
TPCString g_oHeight;
TPCString g_oXPos;
TPCString g_oYPos;
TPCString g_oAnimSync;

constexpr unsigned int STATE_CAN_FOCUS = TGUIWidget::STATE_ENABLED | TGUIWidget::STATE_VISIBLE;

using WidgetPath = TArray<TGUIWidget*>;

// From the widget up to its root.
void GetPath(TGUIWidget* widget, WidgetPath& path)
{
	for (; widget != nullptr; widget = widget->GetParentWidget())
		path.Push(widget);
}

// Leaves only what the paths don't share. Returns the first they do share, or null.
TGUIWidget* SplitPaths(WidgetPath& a, WidgetPath& b)
{
	TGUIWidget* shared = nullptr;
	while (a.GetNumElements() > 0 && b.GetNumElements() > 0 && a[a.GetNumElements() - 1] == b[b.GetNumElements() - 1])
	{
		shared = a[a.GetNumElements() - 1];
		a.Pop();
		b.Pop();
	}
	return shared;
}

void ChangeSize(short& size, int value, bool& validated)
{
	if (size != value)
		validated = false;
	size = static_cast<short>(value);
}

void GetOptionalShort(const PPropertyValue* value, short& number)
{
	if (value != nullptr)
		number = static_cast<short>(value->GetInteger());
}

} // namespace

TObject* TGUIWidget::CreateObject()
{
	return nullptr;
}

TObject* TGUIWidget::CreateObjectInPlace(void*)
{
	return nullptr;
}

void TGUIWidget::InitialiseStatic()
{
	TCStringPool* pool = TSystem::GetCStringPool();
	g_oWidget = pool->Get("widget");
	g_oName = pool->Get("name");
	g_oStyle = pool->Get("style");
	g_oType = pool->Get("type");
	g_oLayout = pool->Get("layout");
	g_oWidth = pool->Get("width");
	g_oHeight = pool->Get("height");
	g_oXPos = pool->Get("xpos");
	g_oYPos = pool->Get("ypos");
	g_oAnimSync = pool->Get("animsync");

	ms_oPropertySet = new PropertySet(4, 0);
	ms_oPropertySetOrdered = new OrderedPropertySet(4);
	using Set = void (TGUIWidget::*)(const PPropertyValue&);
	using Get = PPropertyValue (TGUIWidget::*)() const;
	const auto addSpec = [](TGUIPropertySpec* spec)
	{
		ms_oPropertySet->Push(spec);
		ms_oPropertySetOrdered->Insert(spec);
	};
	// Deserialise and Serialise take care of these.
	const auto add = [&](const TPCString& name, Set set, Get get, const TClass* type)
	{
		addSpec(new TGUIPropertySpecSimple(name, static_cast<TGUIPropertySpecSimple::SetFunction>(set),
		                                   static_cast<TGUIPropertySpecSimple::GetFunction>(get), type, false,
		                                   &m_sClass, 0));
	};
	const auto addEnum = [&](const char* name, Set set, Get get, int count, const char* const* names)
	{
		addSpec(new TGUIPropertySpecSimple(pool->Get(name), static_cast<TGUIPropertySpecSimple::SetFunction>(set),
		                                   static_cast<TGUIPropertySpecSimple::GetFunction>(get),
		                                   PPropertyValue::TYPE_INT, true, &m_sClass, 0, count, names));
	};
	add(g_oName, &TGUIWidget::Set_name_property, &TGUIWidget::Get_name_property, PPropertyValue::TYPE_TPCSTRING);
	addEnum("sizemode_horiz", &TGUIWidget::Set_sizemode_horiz_property, &TGUIWidget::Get_sizemode_horiz_property, 3,
	        ms_paSizeModeNames);
	addEnum("sizemode_vert", &TGUIWidget::Set_sizemode_vert_property, &TGUIWidget::Get_sizemode_vert_property, 3,
	        ms_paSizeModeNames);
	addEnum("placemode", &TGUIWidget::Set_placemode_property, &TGUIWidget::Get_placemode_property, 2,
	        ms_paPlaceModeNames);
	add(g_oXPos, &TGUIWidget::Set_xpos_property, &TGUIWidget::Get_xpos_property, PPropertyValue::TYPE_INT);
	add(g_oYPos, &TGUIWidget::Set_ypos_property, &TGUIWidget::Get_ypos_property, PPropertyValue::TYPE_INT);
	add(g_oWidth, &TGUIWidget::Set_width_property, &TGUIWidget::Get_width_property, PPropertyValue::TYPE_INT);
	add(g_oHeight, &TGUIWidget::Set_height_property, &TGUIWidget::Get_height_property, PPropertyValue::TYPE_INT);
	add(g_oAnimSync, &TGUIWidget::Set_animsync_property, &TGUIWidget::Get_animsync_property,
	    PPropertyValue::TYPE_FLOAT);

	ms_widget_info = new TGUIWidgetInfo();
	const auto addState = [&](const char* name, unsigned int mask)
	{
		TGUIStateVarInfo info;
		info.m_oName = pool->Get(name);
		info.m_uiMask = mask;
		ms_widget_info->GetStateVarSet().Insert(info);
	};
	addState("Enabled", STATE_ENABLED);
	addState("Visible", STATE_VISIBLE);
	addState("Focused", STATE_FOCUSED);
	addState("Rollover", STATE_ROLLOVER);
	addState("Selected", STATE_SELECTED);
	ms_widget_info->SetWidgetName(pool->Get("TGUIWidget"));
	ms_widget_info->SetWidgetLabel(pool->Get("Widget"));
	ms_widget_info->SetProperties(ms_oPropertySetOrdered);
	ms_widget_info->SetConcrete(false);
	TGUIInterface::AddWidgetClass(*ms_widget_info);
}

void TGUIWidget::DeinitialiseStatic()
{
	delete ms_widget_info;
	ms_widget_info = nullptr;
	for (int i = 0; i < ms_oPropertySet->GetNumElements(); ++i)
		delete (*ms_oPropertySet)[i];
	delete ms_oPropertySet;
	delete ms_oPropertySetOrdered;
	ms_oPropertySet = nullptr;
	ms_oPropertySetOrdered = nullptr;
	delete[] ms_paDirectionName;
	ms_paDirectionName = nullptr;
}

TGUIWidget::TGUIWidget() : m_oInputEmitter(this), m_oPaintEmitter(this)
{
}

TGUIWidget::TGUIWidget(const TGUIWidget& other)
    : TGUIDeserialisable(other), TNode(), m_oInputEmitter(this), m_oPaintEmitter(this),
      m_pInterface(other.m_pInterface), m_pWidgetInfo(other.m_pWidgetInfo), m_oName(other.m_oName), m_iX(other.m_iX),
      m_iY(other.m_iY), m_iWidth(other.m_iWidth), m_iHeight(other.m_iHeight), m_eSizeModeHoriz(other.m_eSizeModeHoriz),
      m_eSizeModeVert(other.m_eSizeModeVert), m_ePlaceMode(other.m_ePlaceMode), m_fAnimSync(other.m_fAnimSync),
      m_uiState(other.m_uiState)
{
	if (other.m_pStyle != nullptr)
	{
		SetStyle(other.m_pStyle);
		if (other.m_aParameters != nullptr)
		{
			const int count = std::min(m_uiParameterCount, other.m_uiParameterCount);
			std::copy_n(other.m_aParameters.get(), count, m_aParameters.get());
		}
		std::copy_n(other.m_aComponentCaches.get(), m_pWidgetInfo->GetComponentCount(), m_aComponentCaches.get());
	}
	if (other.m_pLayoutManager != nullptr)
		SetLayoutManager(other.m_pLayoutManager->Clone());
	// As in the original, a child of the copied widget loses them again in NotifyParentChange.
	for (StateSlaveInfo* slave = other.m_oStateSlaves.Head(); slave != nullptr;
	     slave = other.m_oStateSlaves.Next(slave))
		AddStateSlave(slave->m_pWidget, slave->m_uiMask);
	// Without the commands, as in the original.
	for (TGUIWidgetAction* action = other.m_oActions.Head(); action != nullptr; action = other.m_oActions.Next(action))
		AddAction(action->GetDoodadID(), action->GetLabel(), 0);
	for (TGUIWidget* child = other.m_oChildren.Begin(); child != other.m_oChildren.End(); child = child->Next())
		AddWidgetPrivate(child->Clone());
}

TGUIWidget::~TGUIWidget()
{
	if (m_pParent != nullptr)
		m_pParent->RemoveWidget(this);
	while (StateSlaveInfo* slave = m_oStateSlaves.Head())
	{
		m_oStateSlaves.Remove(slave);
		delete slave;
	}
	while (TGUIWidgetAction* action = m_oActions.Head())
	{
		m_oActions.Remove(action);
		delete action;
	}
	DeleteAllWidgets();
}

void* TGUIWidget::operator new(std::size_t size)
{
	return TGUINew(static_cast<unsigned int>(size));
}

void* TGUIWidget::operator new(std::size_t, void* place)
{
	return place;
}

void* TGUIWidget::operator new[](std::size_t size)
{
	return TGUINew(static_cast<unsigned int>(size));
}

void TGUIWidget::operator delete(void* memory)
{
	TGUIDelete(memory);
}

void TGUIWidget::operator delete[](void* memory)
{
	TGUIDelete(memory);
}

void TGUIWidget::Create(TGUIInterface* interface_, TGUIStyle* style, const TPCString& name)
{
	m_pInterface = interface_;
	SetStyle(style);
	m_oName = name;
}

bool TGUIWidget::Deserialise(const PProperties* properties)
{
	TGUIInterface* const interface_ = GetInterface();
	const auto optional = [&](const TPCString& name, const TClass* type)
	{ return GetOptionalProperty(properties, name, type); };
	GetOptionalShort(optional(g_oWidth, PPropertyValue::TYPE_INT), m_iWidth);
	GetOptionalShort(optional(g_oHeight, PPropertyValue::TYPE_INT), m_iHeight);
	GetOptionalShort(optional(g_oXPos, PPropertyValue::TYPE_INT), m_iX);
	GetOptionalShort(optional(g_oYPos, PPropertyValue::TYPE_INT), m_iY);
	if (const PPropertyValue* sync = optional(g_oAnimSync, PPropertyValue::TYPE_FLOAT))
		m_fAnimSync = sync->GetFloat();

	TGUIStyle* style = nullptr;
	if (const PPropertyValue* value = properties->GetProperty(g_oStyle))
	{
		if (!value->IsType(PPropertyValue::TYPE_TPCSTRING))
		{
			interface_->Error(TCString("TGUIWidget: Incorrect type of 'style' property"));
			return false;
		}
		style = interface_->FindStyleInstance(value->GetTPCString());
	}
	TPCString name;
	if (const PPropertyValue* value = properties->GetProperty(g_oName))
	{
		if (!value->IsType(PPropertyValue::TYPE_TPCSTRING))
		{
			interface_->Error(TCString("TGUIWidget: Incorrect type of 'name' property"));
			return false;
		}
		name = value->GetTPCString();
	}
	if (!TGUIDeserialisable::Deserialise(properties))
		return false;
	SetStyle(style);
	m_oName = name;
	if (!DeserialiseState(properties) || !DeserialiseParameters(properties) || !DeserialiseChildren(properties))
		return false;

	const PPropertyValue* layout = properties->GetProperty(g_oLayout);
	if (layout == nullptr)
	{
		SetLayoutManager(nullptr);
		return true;
	}
	if (!layout->IsType(PPropertyValue::TYPE_PROPS))
	{
		interface_->Error(TCString("TGUIWidget: Incorrect type of 'layout' property"));
		return false;
	}
	TGUIDeserialisable* object = TGUIDeserialisable::Create(interface_, layout->GetProperties());
	if (object == nullptr)
		return false;
	// The original doesn't check the class.
	if (!object->IsA(TGUILayoutManager::m_sClass))
	{
		interface_->Error(TCString("TGUIWidget: The layout is not a layout manager"));
		delete object;
		return false;
	}
	SetLayoutManager(static_cast<TGUILayoutManager*>(object));
	object->Deserialise(layout->GetProperties()); // errors don't stop the widget
	return true;
}

bool TGUIWidget::Serialise(PProperties* properties)
{
	TGUIDeserialisable::Serialise(properties);
	properties->PutProperty(g_oName, PPropertyValue(m_oName));
	if (m_eSizeModeHoriz == SIZE_FIXED)
		properties->PutProperty(g_oWidth, PPropertyValue(static_cast<int>(m_iWidth)));
	if (m_eSizeModeVert == SIZE_FIXED)
		properties->PutProperty(g_oHeight, PPropertyValue(static_cast<int>(m_iHeight)));
	if (m_ePlaceMode == PLACE_FIXED || m_pParent == nullptr || m_pParent->m_pLayoutManager == nullptr)
	{
		properties->PutProperty(g_oXPos, PPropertyValue(static_cast<int>(m_iX)));
		properties->PutProperty(g_oYPos, PPropertyValue(static_cast<int>(m_iY)));
	}
	if (m_fAnimSync != 0.0f)
		properties->PutProperty(g_oAnimSync, PPropertyValue(m_fAnimSync));
	if (m_pStyle != nullptr)
		properties->PutProperty(g_oStyle, PPropertyValue(m_pStyle->GetName()));
	if (m_pLayoutManager != nullptr)
	{
		auto* layout = new PProperties();
		properties->PutProperty(g_oLayout, PPropertyValue(layout));
		m_pLayoutManager->Serialise(layout);
	}
	return SerialiseState(properties) && SerialiseParameters(properties) && SerialiseChildren(properties);
}

bool TGUIWidget::DeserialiseState(const PProperties* properties)
{
	m_uiState = STATE_ENABLED | STATE_VISIBLE;
	for (int i = 0; i < m_pWidgetInfo->GetStateVarCount(); ++i)
	{
		const TGUIStateVarInfo* info = m_pWidgetInfo->GetStateVarInfo(i);
		const PPropertyValue* value = properties->GetProperty(info->m_oName);
		if (value == nullptr)
			continue;
		if (!value->IsType(PPropertyValue::TYPE_BOOL))
		{
			GetInterface()->Error(TCString("TGUIWidget: Incorrect type of state variable '") +
			                      info->m_oName.GetCString() + "'");
			return false;
		}
		Set_state_property(i, value->GetBoolean());
	}
	return true;
}

bool TGUIWidget::SerialiseState(PProperties* properties)
{
	for (int i = 0; i < m_pWidgetInfo->GetStateVarCount(); ++i)
		properties->PutProperty(m_pWidgetInfo->GetStateVarInfo(i)->m_oName, PPropertyValue(Get_state_property(i)));
	return true;
}

bool TGUIWidget::DeserialiseParameters(const PProperties* properties)
{
	if (m_pStyle == nullptr)
		return true;
	m_uiParameterCount = static_cast<unsigned char>(m_pStyle->GetParameterCount());
	for (int i = 0; i < m_uiParameterCount; ++i)
	{
		const TGUIStyleParameterInfo* info = m_pStyle->GetParameterInfo(i);
		const PPropertyValue* value = properties->GetProperty(info->GetName());
		if (value == nullptr)
			continue;
		const bool isName = value->IsType(PPropertyValue::TYPE_TPCSTRING);
		if (isName && info->GetType() == &TGUITextureSection::m_sClass)
		{
			TGUITextureSection* section = GetInterface()->FindTextureSection(value->GetTPCString());
			if (section == nullptr)
			{
				GetInterface()->Error(TCString("TGUIWidget: Cannot find texture section ") +
				                      value->GetTPCString().GetCString() + " for style parameter '" +
				                      info->GetName().GetCString() + "'");
				return false;
			}
			m_aParameters[static_cast<std::size_t>(i)] = PPropertyValue(static_cast<TObject*>(section));
		}
		else if (isName && info->GetType() == PPropertyValue::TYPE_TLSTRING)
		{
			m_aParameters[static_cast<std::size_t>(i)] =
			    TSystem::GetLocale()->GetTemporary(TWString(value->GetTPCString().GetCString()));
		}
		else if (value->IsType(info->GetType()))
			m_aParameters[static_cast<std::size_t>(i)] = *value;
		else
		{
			GetInterface()->Error(TCString("TGUIWidget: Incorrect type of style parameter '") +
			                      info->GetName().GetCString() + "'");
			return false;
		}
	}
	return true;
}

bool TGUIWidget::SerialiseParameters(PProperties* properties)
{
	if (m_pStyle == nullptr)
		return true;
	for (int i = 0; i < m_pStyle->GetParameterCount(); ++i)
	{
		PPropertyValue value = m_aParameters[static_cast<std::size_t>(i)];
		if (value.IsEmpty())
			continue;
		if (value.IsType(&TGUITextureSection::m_sClass))
			value = static_cast<const TGUITextureSection*>(value.GetTObject())->GetName();
		properties->PutProperty(m_pStyle->GetParameterInfo(i)->GetName(), value);
	}
	return true;
}

bool TGUIWidget::DeserialiseChildren(const PProperties* properties)
{
	auto position = properties->Begin();
	while (const PProperties::PProperty* property = properties->FindProperty(g_oWidget, position))
	{
		if (!property->GetValue()->IsType(PPropertyValue::TYPE_PROPS))
		{
			GetInterface()->Error(TCString("TGUIWidget: Incorrect type of 'widget' property"));
			return false;
		}
		PProperties* const childProperties = property->GetValue()->GetProperties();
		if (const PPropertyValue* styleName = childProperties->GetProperty(g_oStyle))
		{
			const TGUIStyle* style = GetInterface()->FindStyleInstance(styleName->GetTPCString());
			if (style == nullptr)
			{
				GetInterface()->Error(TCString("TGUIWidget: Unknown widget style '") +
				                      styleName->GetTPCString().GetCString() + "'");
				return false;
			}
			// The style decides the class. The original crashes if the file doesn't name one.
			childProperties->PutPropertyUnique(g_oType, PPropertyValue(style->GetWidgetInfo()->GetWidgetName()));
		}
		TGUIDeserialisable* object = TGUIDeserialisable::Create(GetInterface(), childProperties);
		if (object == nullptr)
			return false;
		// The original doesn't check the class.
		if (!object->IsA(m_sClass))
		{
			GetInterface()->Error(TCString("TGUIWidget: The child is not a widget"));
			delete object;
			return false;
		}
		auto* child = static_cast<TGUIWidget*>(object);
		child->Deserialise(childProperties); // errors don't stop the parent
		AddWidgetPrivate(child);
		child->SetState(STATE_FOCUSED, 0u);
	}
	return true;
}

bool TGUIWidget::SerialiseChildren(PProperties* properties)
{
	for (TGUIWidget* child = m_oChildren.Begin(); child != m_oChildren.End(); child = child->Next())
	{
		auto* childProperties = new PProperties();
		properties->PutProperty(g_oWidget, PPropertyValue(childProperties));
		child->Serialise(childProperties);
	}
	return true;
}

int TGUIWidget::GetPropertyCount() const
{
	return m_pWidgetInfo->GetPropertyCount() + (m_pStyle != nullptr ? m_pStyle->GetParameterCount() : 0);
}

const TGUIPropertySpec* TGUIWidget::GetPropertyInfo(int index) const
{
	const int count = m_pWidgetInfo->GetPropertyCount();
	if (index < count)
		return m_pWidgetInfo->GetPropertyInfo(index);
	return m_pStyle->GetParameterInfo(index - count)->GetPropertySpec();
}

const TGUIPropertySpec* TGUIWidget::FindPropertyInfo(const TPCString& name) const
{
	const TGUIPropertySpec* spec = TGUIDeserialisable::FindPropertyInfo(name);
	if (spec != nullptr || m_pStyle == nullptr)
		return spec;
	const TGUIStyleParameterInfo* parameter = m_pStyle->GetParameterInfo(name);
	return parameter != nullptr ? parameter->GetPropertySpec() : nullptr;
}

bool TGUIWidget::ValidatePropertyInfo(const TGUIPropertySpec* spec) const
{
	return spec != nullptr &&
	       (GetClass().IsA(*spec->GetSourceClass()) || spec->GetSourceClass()->IsA(TGUIStyle::m_sClass));
}

void TGUIWidget::SetInterface(TGUIInterface* interface_)
{
	m_pInterface = interface_;
	for (TGUIWidget* child = m_oChildren.Begin(); child != m_oChildren.End(); child = child->Next())
	{
		if (child->GetInterface() != interface_)
			child->SetInterface(interface_);
	}
}

TGUIInterface* TGUIWidget::GetInterface() const
{
	return m_pInterface;
}

const TArray<TGUIPropertySpec*>* TGUIWidget::GetPropertyInfoSet() const
{
	return ms_oPropertySet;
}

const TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* TGUIWidget::GetPropertyInfoOrderedSet() const
{
	return ms_oPropertySetOrdered;
}

bool TGUIWidget::ManagesChildren() const
{
	return false;
}

bool TGUIWidget::AllowsChildren() const
{
	return true;
}

bool TGUIWidget::AcceptsFocus() const
{
	return false;
}

TGUIWidget* TGUIWidget::AllowsFocus(TGUIWidget* widget)
{
	return m_pParent != nullptr ? m_pParent->AllowsFocus(widget) : nullptr;
}

void TGUIWidget::NotifyDescendantAddition(TGUIWidget* widget)
{
	if (m_pParent != nullptr)
		m_pParent->NotifyDescendantAddition(widget);
}

void TGUIWidget::NotifyDescendantRemoval(TGUIWidget* widget)
{
	if (m_pParent != nullptr)
		m_pParent->NotifyDescendantRemoval(widget);
}

void TGUIWidget::NotifyDescendantRemoved(TGUIWidget* widget, TGUIWidget* parent)
{
	if (m_pParent != nullptr)
		m_pParent->NotifyDescendantRemoved(widget, parent);
}

// The original crashes without a screen, here and in RequestFocus.
void TGUIWidget::NotifyFocusLost(TGUIWidget*, TGUIWidget*)
{
	if (TGUIScreen* screen = GetScreen())
		screen->ReleaseFocus(this);
}

void TGUIWidget::NotifyFocusGained(TGUIWidget*, TGUIWidget*)
{
}

void TGUIWidget::NotifySlaveStateChanged(TGUIWidget*, unsigned int)
{
}

void TGUIWidget::NotifyParentChange(TGUIWidget* parent)
{
	while (StateSlaveInfo* slave = m_oStateSlaves.Head())
	{
		m_oStateSlaves.Remove(slave);
		delete slave;
	}
	if (parent != nullptr)
		parent->NotifyDescendantAddition(this);
}

bool TGUIWidget::OnButtonPress(TInputInterface::InputEvent* event, int)
{
	TGUIWidgetInputEvent thrown{event};
	m_oInputEmitter.Throw(&thrown);
	if (thrown.m_bHandled)
		return true;

	TGUIWidgetAction* action = m_oActions.Head();
	while (action != nullptr && action->GetDoodadID() != event->GetDoodad())
		action = m_oActions.Next(action);
	if (action == nullptr)
		return false;
	if (action->IsEnabled() && !action->GetLabel().GetLocalisedString().IsEmpty())
	{
		TGUIScreen* screen = GetScreen();
		if (screen != nullptr && screen->GetInputContext() != nullptr) // the original crashes without them
			screen->GetInputContext()->FireWidgetAction(this, action);
		action->Throw(this);
	}
	return true;
}

bool TGUIWidget::OnButtonRepeat(TInputInterface::InputEvent* event, int)
{
	TGUIWidgetInputEvent thrown{event};
	m_oInputEmitter.Throw(&thrown);
	return thrown.m_bHandled;
}

bool TGUIWidget::OnButtonRelease(TInputInterface::InputEvent* event, int)
{
	TGUIWidgetInputEvent thrown{event};
	m_oInputEmitter.Throw(&thrown);
	return thrown.m_bHandled;
}

bool TGUIWidget::OnButtonHit(TInputInterface::InputEvent* event, int)
{
	TGUIWidgetInputEvent thrown{event};
	m_oInputEmitter.Throw(&thrown);
	return thrown.m_bHandled;
}

bool TGUIWidget::OnAxisMove(TInputInterface::InputEvent* event, int)
{
	TGUIWidgetInputEvent thrown{event};
	m_oInputEmitter.Throw(&thrown);
	return thrown.m_bHandled;
}

bool TGUIWidget::OnPointerMove(int, int)
{
	return false;
}

bool TGUIWidget::OnPointerEnter()
{
	SetState(STATE_ROLLOVER, STATE_ROLLOVER);
	return false;
}

bool TGUIWidget::OnPointerExit()
{
	SetState(STATE_ROLLOVER, 0u);
	return false;
}

bool TGUIWidget::OnPaint(TGUIDisplayContext* context)
{
	if (m_pStyle != nullptr)
		m_pStyle->Paint(context, this, m_uiState, m_aParameters.get(), m_aComponentCaches.get());
	TGUIWidgetPaintEvent event{context};
	m_oPaintEmitter.Throw(&event);
	return false;
}

void TGUIWidget::Pack()
{
}

const TGUIWidgetInfo* TGUIWidget::GetStaticWidgetInfo()
{
	return ms_widget_info;
}

const TGUIWidgetInfo* TGUIWidget::GetWidgetInfo() const
{
	return m_pWidgetInfo;
}

const TPCString& TGUIWidget::GetName() const
{
	return m_oName;
}

void TGUIWidget::SetName(const TPCString& name)
{
	m_oName = name;
}

void TGUIWidget::AddWidget(TGUIWidget* child, bool atHead)
{
	if (atHead)
		m_oChildren.InsertHead(child);
	else
		m_oChildren.InsertTail(child);
	child->m_pParent = this;
	child->SetInterface(GetInterface());
	child->NotifyParentChange(this);
	child->RemoveFocus();
}

void TGUIWidget::AddWidgetBefore(TGUIWidget* child, TGUIWidget* next)
{
	m_oChildren.InsertBefore(child, next);
	child->m_pParent = this;
	child->SetInterface(GetInterface());
	child->NotifyParentChange(this);
	child->RemoveFocus();
}

// For children that can't have the focus yet.
void TGUIWidget::AddWidgetPrivate(TGUIWidget* child)
{
	m_oChildren.InsertTail(child);
	child->m_pParent = this;
	child->SetInterface(GetInterface());
	child->NotifyParentChange(this);
}

void TGUIWidget::RemoveWidget(TGUIWidget* child)
{
	NotifyDescendantRemoval(child);
	TGUIWidget* const parent = child->m_pParent;
	m_oChildren.Remove(child);
	child->m_pParent = nullptr;
	child->NotifyParentChange(nullptr);
	NotifyDescendantRemoved(child, parent);
}

void TGUIWidget::RemoveAllWidgets()
{
	while (m_oChildren.Begin() != m_oChildren.End())
		RemoveWidget(m_oChildren.Begin());
}

void TGUIWidget::DeleteAllWidgets()
{
	while (m_oChildren.Begin() != m_oChildren.End())
	{
		TGUIWidget* child = m_oChildren.Begin();
		RemoveWidget(child);
		delete child;
	}
}

const TNodeList<TGUIWidget>& TGUIWidget::GetChildren() const
{
	return m_oChildren;
}

int TGUIWidget::GetChildCount() const
{
	return m_oChildren.Count();
}

TGUIWidget* TGUIWidget::GetParentWidget() const
{
	return m_pParent;
}

TGUIWindow* TGUIWidget::GetWindow()
{
	for (TGUIWidget* widget = this; widget != nullptr; widget = widget->m_pParent)
	{
		if (widget->IsA(TGUIWindow::m_sClass))
			return static_cast<TGUIWindow*>(widget);
	}
	return nullptr;
}

TGUIScreen* TGUIWidget::GetScreen()
{
	for (TGUIWidget* widget = this; widget != nullptr; widget = widget->m_pParent)
	{
		if (widget->IsA(TGUIScreen::m_sClass))
			return static_cast<TGUIScreen*>(widget);
	}
	return nullptr;
}

TGUIWidget* TGUIWidget::FindIndexedChild(int index) const
{
	for (TGUIWidget* child = m_oChildren.Begin(); child != m_oChildren.End(); child = child->Next())
	{
		if (index-- == 0)
			return child;
	}
	return nullptr;
}

TGUIWidget* TGUIWidget::FindNamedChild(const TPCString& name) const
{
	for (TGUIWidget* child = m_oChildren.Begin(); child != m_oChildren.End(); child = child->Next())
	{
		if (child->m_oName == name)
			return child;
		if (TGUIWidget* found = child->FindNamedChild(name))
			return found;
	}
	return nullptr;
}

TGUIWidget* TGUIWidget::FindNamedChild(const char* name) const
{
	return FindNamedChild(TSystem::GetCStringPool()->Get(name));
}

TGUIWidget* TGUIWidget::FindChildManager()
{
	for (TGUIWidget* widget = this; widget != nullptr; widget = widget->m_pParent)
	{
		if (widget->ManagesChildren())
			return widget;
	}
	return this;
}

bool TGUIWidget::IsDescendantOf(const TGUIWidget* widget) const
{
	for (const TGUIWidget* parent = m_pParent; parent != nullptr; parent = parent->m_pParent)
	{
		if (parent == widget)
			return true;
	}
	return false;
}

bool TGUIWidget::IsAncestorOf(const TGUIWidget* widget) const
{
	return widget->IsDescendantOf(this);
}

// The original calls `filter` twice for this widget.
void TGUIWidget::RecurseTree(TreeCallback before, TreeCallback after, TreeCallback filter, void* data)
{
	if (filter != nullptr && !filter(this, data))
		return;
	if (before != nullptr)
		before(this, data);
	RecurseTree2(before, after, filter, data);
	if (after != nullptr)
		after(this, data);
}

// The callbacks can remove the child they get.
void TGUIWidget::RecurseTree2(TreeCallback before, TreeCallback after, TreeCallback filter, void* data)
{
	if (filter != nullptr && !filter(this, data))
		return;
	TGUIWidget* next;
	for (TGUIWidget* child = m_oChildren.Begin(); child != m_oChildren.End(); child = next)
	{
		next = child->Next();
		if (before != nullptr)
			before(child, data);
		child->RecurseTree2(before, after, filter, data);
		if (after != nullptr)
			after(child, data);
	}
}

TGUIWidget* TGUIWidget::FindCommonAncestor(TGUIWidget* a, TGUIWidget* b)
{
	WidgetPath pathA(16, 0);
	WidgetPath pathB(16, 0);
	GetPath(a, pathA);
	GetPath(b, pathB);
	return SplitPaths(pathA, pathB);
}

void TGUIWidget::WalkUpDownTree(TGUIWidget* from, TGUIWidget* to, WalkCallback up, WalkCallback down)
{
	WidgetPath fromPath(16, 0);
	WidgetPath toPath(16, 0);
	GetPath(from, fromPath);
	GetPath(to, toPath);
	SplitPaths(fromPath, toPath);
	for (int i = 0; i < fromPath.GetNumElements(); ++i)
		up(fromPath[i]);
	for (int i = toPath.GetNumElements() - 1; i >= 0; --i)
		down(toPath[i]);
}

void TGUIWidget::OrderChildMovePosition(TGUIWidget* child, int offset)
{
	if (offset < 0 && child != m_oChildren.Begin())
	{
		TGUIWidget* next = child->Prev();
		m_oChildren.Remove(child);
		while (next != m_oChildren.Begin() && ++offset < 0)
			next = next->Prev();
		m_oChildren.InsertBefore(child, next);
	}
	else if (offset > 0 && child != m_oChildren.Last())
	{
		TGUIWidget* prev = child->Next();
		m_oChildren.Remove(child);
		// The original moves the child to the end if the offset is larger than 1.
		while (prev != m_oChildren.Last() && --offset > 0)
			prev = prev->Next();
		m_oChildren.InsertBefore(child, prev->Next());
	}
}

void TGUIWidget::OrderChildSetPosition(TGUIWidget* child, int position)
{
	m_oChildren.Remove(child);
	TGUIWidget* next = m_oChildren.End();
	if (position >= 0 && position <= m_oChildren.Count())
	{
		next = m_oChildren.Begin();
		while (position-- > 0)
			next = next->Next();
	}
	else if (position < -2) // -1 and -2 are both the end, as in the original
	{
		next = m_oChildren.Last();
		while (++position < -2 && next != m_oChildren.Begin())
			next = next->Prev();
	}
	m_oChildren.InsertBefore(child, next);
}

void TGUIWidget::OrderPosition(int position)
{
	if (m_pParent != nullptr)
		m_pParent->OrderChildSetPosition(this, position);
}

void TGUIWidget::OrderBackward()
{
	if (m_pParent != nullptr)
		m_pParent->OrderChildMovePosition(this, 1);
}

void TGUIWidget::OrderForward()
{
	if (m_pParent != nullptr)
		m_pParent->OrderChildMovePosition(this, -1);
}

void TGUIWidget::OrderToBack()
{
	if (m_pParent != nullptr)
		m_pParent->OrderChildSetPosition(this, 0);
}

void TGUIWidget::OrderToFront()
{
	if (m_pParent != nullptr)
		m_pParent->OrderChildSetPosition(this, -1);
}

int TGUIWidget::GetWidth() const
{
	return m_iWidth;
}

int TGUIWidget::GetHeight() const
{
	return m_iHeight;
}

int TGUIWidget::GetXPos() const
{
	return m_iX;
}

int TGUIWidget::GetYPos() const
{
	return m_iY;
}

void TGUIWidget::GetSize(int& width, int& height) const
{
	width = m_iWidth;
	height = m_iHeight;
}

void TGUIWidget::GetPosition(int& x, int& y) const
{
	x = m_iX;
	y = m_iY;
}

void TGUIWidget::GetBBox(TGUIRectangle& box) const
{
	box.iX = m_iX;
	box.iY = m_iY;
	box.iWidth = m_iWidth;
	box.iHeight = m_iHeight;
}

void TGUIWidget::SetXPos(int x)
{
	m_iX = static_cast<short>(x);
}

void TGUIWidget::SetYPos(int y)
{
	m_iY = static_cast<short>(y);
}

void TGUIWidget::SetPosition(int x, int y)
{
	m_iX = static_cast<short>(x);
	m_iY = static_cast<short>(y);
}

void TGUIWidget::SetPositionCenter()
{
	SetPosition((m_pParent->m_iWidth - m_iWidth) / 2, (m_pParent->m_iHeight - m_iHeight) / 2);
}

void TGUIWidget::SetSize(int width, int height)
{
	if (m_eSizeModeHoriz == SIZE_FIXED || m_eSizeModeVert == SIZE_FIXED)
		return;
	ChangeSize(m_iWidth, width, m_bValidated);
	ChangeSize(m_iHeight, height, m_bValidated);
}

void TGUIWidget::SetWidth(int width)
{
	if (m_eSizeModeHoriz != SIZE_FIXED)
		ChangeSize(m_iWidth, width, m_bValidated);
}

void TGUIWidget::SetHeight(int height)
{
	if (m_eSizeModeVert != SIZE_FIXED)
		ChangeSize(m_iHeight, height, m_bValidated);
}

void TGUIWidget::SetFixedSize(int width, int height)
{
	SetFixedWidth(width);
	SetFixedHeight(height);
}

void TGUIWidget::SetFixedWidth(int width)
{
	ChangeSize(m_iWidth, width, m_bValidated);
	m_eSizeModeHoriz = SIZE_FIXED;
}

void TGUIWidget::SetFixedHeight(int height)
{
	ChangeSize(m_iHeight, height, m_bValidated);
	m_eSizeModeVert = SIZE_FIXED;
}

TGUIWidget::SizeMode TGUIWidget::GetSizeModeHoriz() const
{
	return m_eSizeModeHoriz;
}

TGUIWidget::SizeMode TGUIWidget::GetSizeModeVert() const
{
	return m_eSizeModeVert;
}

void TGUIWidget::SetSizeMode(SizeMode horizontal, SizeMode vertical)
{
	m_eSizeModeHoriz = horizontal;
	m_eSizeModeVert = vertical;
}

void TGUIWidget::SetSizeModeHoriz(SizeMode mode)
{
	m_eSizeModeHoriz = mode;
}

void TGUIWidget::SetSizeModeVert(SizeMode mode)
{
	m_eSizeModeVert = mode;
}

TGUIWidget::PlaceMode TGUIWidget::GetPlaceMode() const
{
	return m_ePlaceMode;
}

void TGUIWidget::SetPlaceMode(PlaceMode mode)
{
	m_ePlaceMode = mode;
}

bool TGUIWidget::CanResizeHoriz() const
{
	const bool managed = m_pParent != nullptr && m_pParent->m_pLayoutManager != nullptr;
	return m_eSizeModeHoriz == SIZE_FIXED || (m_eSizeModeHoriz == SIZE_FREE && !managed);
}

bool TGUIWidget::CanResizeVert() const
{
	const bool managed = m_pParent != nullptr && m_pParent->m_pLayoutManager != nullptr;
	return m_eSizeModeVert == SIZE_FIXED || (m_eSizeModeVert == SIZE_FREE && !managed);
}

bool TGUIWidget::CanMove() const
{
	const bool managed = m_pParent != nullptr && m_pParent->m_pLayoutManager != nullptr;
	return m_ePlaceMode == PLACE_FIXED || (m_ePlaceMode == PLACE_MANAGED && !managed);
}

int TGUIWidget::GetInteriorWidth() const
{
	return m_pStyle != nullptr ? m_iWidth - m_pStyle->GetMarginLeft() - m_pStyle->GetMarginRight() : m_iWidth;
}

int TGUIWidget::GetInteriorHeight() const
{
	return m_pStyle != nullptr ? m_iHeight - m_pStyle->GetMarginTop() - m_pStyle->GetMarginBottom() : m_iHeight;
}

void TGUIWidget::GetInteriorSize(int& width, int& height) const
{
	width = GetInteriorWidth();
	height = GetInteriorHeight();
}

void TGUIWidget::GetMargins(int& left, int& right, int& top, int& bottom)
{
	left = right = top = bottom = 0;
	if (m_pStyle != nullptr)
		m_pStyle->GetMargins(left, right, top, bottom);
}

TGUILayoutManager* TGUIWidget::GetLayoutManager() const
{
	return m_pLayoutManager.get();
}

void TGUIWidget::SetLayoutManager(TGUILayoutManager* manager)
{
	m_pLayoutManager.reset(manager);
}

bool TGUIWidget::IsLayoutValid() const
{
	return m_bLayoutValid;
}

bool TGUIWidget::IsValidated() const
{
	return m_bValidated;
}

void TGUIWidget::SetValidated(bool validated)
{
	m_bValidated = validated;
}

void TGUIWidget::TransformDeviceToWidget(int x, int y, int& widgetX, int& widgetY) const
{
	widgetX = x;
	widgetY = y;
	for (const TGUIWidget* widget = this; widget != nullptr; widget = widget->m_pParent)
	{
		widgetX -= widget->m_iX;
		widgetY -= widget->m_iY;
	}
}

void TGUIWidget::TransformWidgetToDevice(int x, int y, int& deviceX, int& deviceY) const
{
	deviceX = x;
	deviceY = y;
	for (const TGUIWidget* widget = this; widget != nullptr; widget = widget->m_pParent)
	{
		deviceX += widget->m_iX;
		deviceY += widget->m_iY;
	}
}

TGUIWidget* TGUIWidget::GetChildAtPoint(int x, int y, unsigned int mask, unsigned int value)
{
	int childX;
	int childY;
	return GetChildAtPoint(x, y, childX, childY, mask, value);
}

TGUIWidget* TGUIWidget::GetChildAtPoint(int x, int y, int& childX, int& childY, unsigned int mask, unsigned int value)
{
	for (TGUIWidget* child = m_oChildren.Last(); child != m_oChildren.End(); child = child->Prev())
	{
		if (child->IsState(mask, value) && child->HitTest(x, y, childX, childY))
			return child;
	}
	return nullptr;
}

// Returns this widget, without setting `childX` and `childY`, if there is no child there.
TGUIWidget* TGUIWidget::GetDeepestChildAtPoint(int x, int y, int& childX, int& childY, unsigned int mask,
                                               unsigned int value)
{
	TGUIWidget* widget = this;
	while (TGUIWidget* child = widget->GetChildAtPoint(x, y, childX, childY, mask, value))
	{
		x = childX;
		y = childY;
		widget = child;
	}
	return widget;
}

bool TGUIWidget::HitTest(int x, int y, int& widgetX, int& widgetY)
{
	const int left = x - m_iX;
	const int top = y - m_iY;
	if (left < 0 || left >= m_iWidth || top < 0 || top >= m_iHeight)
		return false;
	widgetX = left;
	widgetY = top;
	return true;
}

TGUIWidget* TGUIWidget::HitTestDeepest(int x, int y, int& childX, int& childY, unsigned int mask, unsigned int value)
{
	for (TGUIWidget* child = m_oChildren.Last(); child != m_oChildren.End(); child = child->Prev())
	{
		if (!child->IsState(mask, value) || !child->HitTest(x, y, childX, childY))
			continue;
		if (TGUIWidget* found = child->HitTestDeepest(childX, childY, childX, childY, mask, value))
			return found;
	}
	if (m_pWidgetInfo->GetComponentCount() != 0 &&
	    (m_pStyle == nullptr ||
	     !m_pStyle->HitTest(this, x, y, m_uiState, m_aParameters.get(), m_aComponentCaches.get())))
		return nullptr;
	childX = x;
	childY = y;
	return this;
}

void TGUIWidget::SetState(unsigned int mask, unsigned int value)
{
	const unsigned int before = m_uiState;
	m_uiState = (before & ~mask) | (value & mask);
	const unsigned int changed = before ^ m_uiState;

	const bool couldFocus = (before & STATE_CAN_FOCUS) == STATE_CAN_FOCUS;
	const bool canFocus = IsState(STATE_CAN_FOCUS, STATE_CAN_FOCUS);
	if (couldFocus && !canFocus)
	{
		if (TGUIScreen* screen = GetScreen())
			screen->NotifyDescendantCantFocus(this);
	}
	else if (!couldFocus && canFocus && CanFocus())
	{
		if (TGUIScreen* screen = GetScreen())
			screen->NotifyDescendantCanFocus(this);
	}

	if (changed == 0)
		return;
	InvalidateComponentCache(false);
	for (StateSlaveInfo* slave = m_oStateSlaves.Head(); slave != nullptr; slave = m_oStateSlaves.Next(slave))
	{
		const unsigned int bits = slave->m_uiMask & changed & (m_uiState ^ slave->m_pWidget->m_uiState);
		if (bits == 0)
			continue;
		slave->m_pWidget->SetState(bits, m_uiState & bits);
		slave->m_pWidget->NotifySlaveStateChanged(this, bits);
	}
}

void TGUIWidget::SetState(unsigned int mask, bool on)
{
	SetState(mask, on ? mask : 0u);
}

bool TGUIWidget::IsState(unsigned int mask) const
{
	return (m_uiState & mask) != 0;
}

bool TGUIWidget::IsState(unsigned int mask, unsigned int value) const
{
	return (m_uiState & mask) == value;
}

void TGUIWidget::SetEnabled(bool enabled)
{
	SetState(STATE_ENABLED, enabled);
}

void TGUIWidget::SetFocused(bool focused)
{
	SetState(STATE_FOCUSED, focused);
}

void TGUIWidget::SetVisible(bool visible)
{
	SetState(STATE_VISIBLE, visible);
}

void TGUIWidget::SetRollover(bool rollover)
{
	SetState(STATE_ROLLOVER, rollover);
}

void TGUIWidget::SetSelected(bool selected)
{
	SetState(STATE_SELECTED, selected);
}

bool TGUIWidget::IsEnabled() const
{
	return IsState(STATE_ENABLED);
}

bool TGUIWidget::IsFocused() const
{
	return IsState(STATE_FOCUSED);
}

bool TGUIWidget::IsVisible() const
{
	return IsState(STATE_VISIBLE);
}

bool TGUIWidget::IsRollover() const
{
	return IsState(STATE_ROLLOVER);
}

bool TGUIWidget::IsSelected() const
{
	return IsState(STATE_SELECTED);
}

void TGUIWidget::AddStateSlave(TGUIWidget* slave, unsigned int mask)
{
	for (StateSlaveInfo* info = m_oStateSlaves.Head(); info != nullptr; info = m_oStateSlaves.Next(info))
	{
		if (info->m_pWidget == slave)
		{
			info->m_uiMask |= mask;
			return;
		}
	}
	m_oStateSlaves.InsertTail(new StateSlaveInfo(slave, mask));
}

void TGUIWidget::RemoveStateSlave(TGUIWidget* slave, unsigned int mask)
{
	for (StateSlaveInfo* info = m_oStateSlaves.Head(); info != nullptr; info = m_oStateSlaves.Next(info))
	{
		if (info->m_pWidget != slave)
			continue;
		info->m_uiMask &= ~mask;
		if (info->m_uiMask == 0)
		{
			m_oStateSlaves.Remove(info);
			delete info;
		}
		return;
	}
}

unsigned int TGUIWidget::GetStateSlaveMask(TGUIWidget* slave)
{
	for (StateSlaveInfo* info = m_oStateSlaves.Head(); info != nullptr; info = m_oStateSlaves.Next(info))
	{
		if (info->m_pWidget == slave)
			return info->m_uiMask;
	}
	return 0;
}

TDList<TGUIWidget::StateSlaveInfo>& TGUIWidget::GetStateSlaveList()
{
	return m_oStateSlaves;
}

bool TGUIWidget::CanFocus()
{
	for (const TGUIWidget* widget = this; widget != nullptr; widget = widget->m_pParent)
	{
		if (!widget->IsState(STATE_CAN_FOCUS, STATE_CAN_FOCUS))
			return false;
	}
	return true;
}

void TGUIWidget::RequestFocus()
{
	if (TGUIScreen* screen = GetScreen())
		screen->ChangeWidgetFocus(this, false);
}

void TGUIWidget::RemoveFocus()
{
	SetState(STATE_FOCUSED, 0u);
	for (TGUIWidget* child = m_oChildren.Begin(); child != m_oChildren.End(); child = child->Next())
		child->RemoveFocus();
}

// Changes only the label if there is one for the doodad.
TGUIWidgetAction* TGUIWidget::AddAction(int doodad, const TLString& label, int command)
{
	for (TGUIWidgetAction* action = m_oActions.Head(); action != nullptr; action = m_oActions.Next(action))
	{
		if (action->GetDoodadID() == doodad)
		{
			action->SetLabel(label);
			return action;
		}
	}
	auto* action = new TGUIWidgetAction(doodad, label, command, true);
	m_oActions.InsertTail(action);
	return action;
}

TDList<TGUIWidgetAction>& TGUIWidget::GetActionList()
{
	return m_oActions;
}

TGUIStyle* TGUIWidget::GetStyle() const
{
	return m_pStyle;
}

void TGUIWidget::SetStyle(TGUIStyle* style)
{
	InvalidateComponentCache(false);
	if (style == nullptr)
	{
		m_pStyle = nullptr;
		m_aParameters.reset();
		m_aComponentCaches.reset();
		return;
	}
	// The next one must have the same parameters (TGUIStyle::IsCompatibleWith).
	const bool first = m_pStyle == nullptr;
	m_pStyle = style;
	if (first)
	{
		m_uiParameterCount = static_cast<unsigned char>(style->GetParameterCount());
		m_aParameters.reset(m_uiParameterCount != 0 ? new PPropertyValue[m_uiParameterCount] : nullptr);
		InitParameters(0, m_uiParameterCount);
		m_aComponentCaches =
		    std::make_unique<TGUIComponentCache[]>(static_cast<std::size_t>(m_pWidgetInfo->GetComponentCount()));
	}
	style->ApplyFixedWidgetProperties(this);
}

// Parameters keep their values if those still fit.
void TGUIWidget::NotifyStyleChanged()
{
	const auto count = static_cast<unsigned char>(m_pStyle->GetParameterCount());
	if (count == m_uiParameterCount)
		return;
	const std::unique_ptr<PPropertyValue[]> old = std::move(m_aParameters);
	const int oldCount = m_uiParameterCount;
	m_uiParameterCount = count;
	if (count == 0)
		return;
	m_aParameters = std::make_unique<PPropertyValue[]>(count);
	InitParameters(0, count);
	for (int i = 0; i < std::min<int>(oldCount, count); ++i)
	{
		const auto index = static_cast<std::size_t>(i);
		if (old[index].CanBeType(m_pStyle->GetParameterInfo(i)->GetType()))
			m_aParameters[index] = old[index];
	}
}

void TGUIWidget::InitParameters(int from, int to)
{
	for (int i = from; i < to; ++i)
	{
		const TClass* type = m_pStyle->GetParameterInfo(i)->GetType();
		if (type == &TGUITextureSection::m_sClass)
			m_aParameters[static_cast<std::size_t>(i)].SetTObject(nullptr);
		else if (type == PPropertyValue::TYPE_TLSTRING)
			m_aParameters[static_cast<std::size_t>(i)].SetTLString(TLString());
	}
}

PPropertyValue TGUIWidget::GetParameter(int index) const
{
	return m_aParameters[static_cast<std::size_t>(index)];
}

void TGUIWidget::SetParameter(int index, const PPropertyValue& value)
{
	m_aParameters[static_cast<std::size_t>(index)] = value;
	if (m_pStyle->GetParameterInfo(index)->GetType() != PPropertyValue::TYPE_UNDEF)
		InvalidateComponentCache(false);
}

void TGUIWidget::SetParameter(int index, const TLString& text)
{
	m_aParameters[static_cast<std::size_t>(index)].SetTLString(text);
	InvalidateComponentCache(false);
}

void TGUIWidget::SetParameter(int index, const TWString& text)
{
	SetParameter(index, TSystem::GetLocale()->GetTemporary(text));
}

void TGUIWidget::SetParameter(int index, TGUITextureSection* section)
{
	m_aParameters[static_cast<std::size_t>(index)].SetTObject(section);
	InvalidateComponentCache(false);
}

bool TGUIWidget::IsReferencingTextureSection(const TGUITextureSection* section) const
{
	if (m_pStyle == nullptr)
		return false;
	for (int i = 0; i < m_pStyle->GetParameterCount(); ++i)
	{
		const PPropertyValue& value = m_aParameters[static_cast<std::size_t>(i)];
		if (value.IsType(&TGUITextureSection::m_sClass) && value.GetTObject() == section)
			return true;
	}
	return false;
}

void TGUIWidget::InvalidateComponentCache(bool recurse)
{
	if (m_pStyle != nullptr)
	{
		for (int i = 0; i < m_pWidgetInfo->GetComponentCount(); ++i)
			m_aComponentCaches[static_cast<std::size_t>(i)].Invalidate();
	}
	if (!recurse)
		return;
	for (TGUIWidget* child = m_oChildren.Begin(); child != m_oChildren.End(); child = child->Next())
		child->InvalidateComponentCache(true);
}

TGUIWidget* TGUIWidget::Paint(TGUIDisplayContext* context, TGUIWidget* start)
{
	if (m_oChildren.Count() == 0)
		return nullptr;
	if (start == nullptr)
	{
		context->PushClip(m_iX, m_iY, m_iWidth, m_iHeight);
		start = m_oChildren.Begin();
	}
	// The context keeps the clips of the widgets around the one where painting stops.
	bool stop = false;
	TGUIWidget* widget = start;
	for (;;)
	{
		if (widget->IsVisible())
		{
			context->PushClip(widget->m_iX, widget->m_iY, widget->m_iWidth, widget->m_iHeight);
			context->SetTimeOffset(widget->m_fAnimSync);
			stop = widget->OnPaint(context);
			if (widget->m_oChildren.Count() != 0)
			{
				widget = widget->m_oChildren.Begin();
				continue;
			}
			context->PopClip();
		}
		while (widget->Next() == widget->m_pParent->m_oChildren.End())
		{
			widget = widget->m_pParent;
			context->PopClip();
			if (widget == this)
				return nullptr;
		}
		widget = widget->Next();
		if (stop)
			return widget;
	}
}

bool TGUIWidget::DoesPaintChildrenFirst() const
{
	return m_bPaintChildrenFirst;
}

void TGUIWidget::SetPaintChildrenFirst(bool first)
{
	m_bPaintChildrenFirst = first;
}

float TGUIWidget::GetAnimSync() const
{
	return m_fAnimSync;
}

void TGUIWidget::SetAnimSync(float seconds)
{
	m_fAnimSync = seconds;
}

void TGUIWidget::GetComponentBBox(int component, int& x, int& y, int& width, int& height)
{
	const TGUIRectangle& box = m_aComponentCaches[static_cast<std::size_t>(component)].GetBBox();
	x = box.iX;
	y = box.iY;
	width = box.iWidth;
	height = box.iHeight;
}

void TGUIWidget::GetComponentInteriorBBox(int component, int& x, int& y, int& width, int& height)
{
	GetComponentBBox(component, x, y, width, height);
	const TGUIStyleRootComponent& root = m_pStyle->GetRootComponent(component);
	x += root.GetMarginLeft();
	y += root.GetMarginTop();
	width -= root.GetMarginLeft() + root.GetMarginRight();
	height -= root.GetMarginTop() + root.GetMarginBottom();
}

void TGUIWidget::SetComponentBBox(int component, int x, int y, int width, int height)
{
	TGUIRectangle box;
	box.iX = x;
	box.iY = y;
	box.iWidth = width;
	box.iHeight = height;
	m_aComponentCaches[static_cast<std::size_t>(component)].SetBBox(box, nullptr);
}

void TGUIWidget::PackChildren()
{
	if (m_pLayoutManager != nullptr)
	{
		m_pLayoutManager->DoPack(this);
		return;
	}
	for (TGUIWidget* child = m_oChildren.Begin(); child != m_oChildren.End(); child = child->Next())
		child->Pack();
}

void TGUIWidget::LayoutChildren(short width, short height)
{
	const bool isFixed = m_eSizeModeHoriz == SIZE_FIXED && m_eSizeModeVert == SIZE_FIXED;
	for (TGUIWidget* child = m_oChildren.Begin(); child != m_oChildren.End(); child = child->Next())
	{
		child->Layout(width, height);
		if (!child->m_bLayoutValid && !isFixed)
			m_bLayoutValid = false;
	}
	if (isFixed)
		return;
	int newWidth = 0;
	int newHeight = 0;
	if (m_pLayoutManager != nullptr)
		m_pLayoutManager->DoLayout(this, newWidth, newHeight);
	if (m_eSizeModeHoriz != SIZE_FIXED)
		ChangeSize(m_iWidth, newWidth, m_bValidated);
	if (m_eSizeModeVert != SIZE_FIXED)
		ChangeSize(m_iHeight, newHeight, m_bValidated);
}

const TPCString& TGUIWidget::GetDirectionName(NeighbourDirection direction)
{
	return ms_paDirectionName[direction];
}

TGUIWidget::NeighbourDirection TGUIWidget::GetDirectionEnum(const TPCString& name)
{
	int direction = 0;
	while (direction < NEIGHBOUR_COUNT && ms_paDirectionName[direction] != name)
		++direction;
	return static_cast<NeighbourDirection>(direction);
}

PPropertyValue TGUIWidget::Get_name_property() const
{
	return PPropertyValue(m_oName);
}

void TGUIWidget::Set_name_property(const PPropertyValue& value)
{
	m_oName = value.GetTPCString();
}

bool TGUIWidget::Val_name_property(const PPropertyValue& value)
{
	return value.CanBeType(PPropertyValue::TYPE_TPCSTRING);
}

PPropertyValue TGUIWidget::Get_sizemode_horiz_property() const
{
	return PPropertyValue(static_cast<int>(m_eSizeModeHoriz));
}

void TGUIWidget::Set_sizemode_horiz_property(const PPropertyValue& value)
{
	m_eSizeModeHoriz = static_cast<SizeMode>(value.GetInteger());
}

bool TGUIWidget::Val_sizemode_horiz_property(const PPropertyValue& value)
{
	return value.CanBeType(PPropertyValue::TYPE_INT) && value.GetInteger() >= SIZE_FIXED &&
	       value.GetInteger() <= SIZE_FREE;
}

PPropertyValue TGUIWidget::Get_sizemode_vert_property() const
{
	return PPropertyValue(static_cast<int>(m_eSizeModeVert));
}

void TGUIWidget::Set_sizemode_vert_property(const PPropertyValue& value)
{
	m_eSizeModeVert = static_cast<SizeMode>(value.GetInteger());
}

bool TGUIWidget::Val_sizemode_vert_property(const PPropertyValue& value)
{
	return Val_sizemode_horiz_property(value);
}

PPropertyValue TGUIWidget::Get_placemode_property() const
{
	return PPropertyValue(static_cast<int>(m_ePlaceMode));
}

void TGUIWidget::Set_placemode_property(const PPropertyValue& value)
{
	m_ePlaceMode = static_cast<PlaceMode>(value.GetInteger());
}

bool TGUIWidget::Val_placemode_property(const PPropertyValue& value)
{
	return value.CanBeType(PPropertyValue::TYPE_INT) &&
	       (value.GetInteger() == PLACE_FIXED || value.GetInteger() == PLACE_MANAGED);
}

PPropertyValue TGUIWidget::Get_xpos_property() const
{
	return PPropertyValue(static_cast<int>(m_iX));
}

void TGUIWidget::Set_xpos_property(const PPropertyValue& value)
{
	m_iX = static_cast<short>(value.GetInteger());
}

bool TGUIWidget::Val_xpos_property(const PPropertyValue& value)
{
	return value.CanBeType(PPropertyValue::TYPE_INT) && value.GetInteger() >= 0;
}

PPropertyValue TGUIWidget::Get_ypos_property() const
{
	return PPropertyValue(static_cast<int>(m_iY));
}

void TGUIWidget::Set_ypos_property(const PPropertyValue& value)
{
	m_iY = static_cast<short>(value.GetInteger());
}

bool TGUIWidget::Val_ypos_property(const PPropertyValue& value)
{
	return Val_xpos_property(value);
}

PPropertyValue TGUIWidget::Get_width_property() const
{
	return PPropertyValue(static_cast<int>(m_iWidth));
}

void TGUIWidget::Set_width_property(const PPropertyValue& value)
{
	ChangeSize(m_iWidth, value.GetInteger(), m_bValidated);
}

bool TGUIWidget::Val_width_property(const PPropertyValue& value)
{
	return value.CanBeType(PPropertyValue::TYPE_INT) &&
	       (m_pParent == nullptr || m_iX + value.GetInteger() < m_pParent->m_iWidth);
}

PPropertyValue TGUIWidget::Get_height_property() const
{
	return PPropertyValue(static_cast<int>(m_iHeight));
}

void TGUIWidget::Set_height_property(const PPropertyValue& value)
{
	ChangeSize(m_iHeight, value.GetInteger(), m_bValidated);
}

bool TGUIWidget::Val_height_property(const PPropertyValue& value)
{
	return value.CanBeType(PPropertyValue::TYPE_INT) &&
	       (m_pParent == nullptr || m_iY + value.GetInteger() < m_pParent->m_iHeight);
}

PPropertyValue TGUIWidget::Get_animsync_property() const
{
	return PPropertyValue(m_fAnimSync);
}

void TGUIWidget::Set_animsync_property(const PPropertyValue& value)
{
	m_fAnimSync = value.GetFloat();
}

bool TGUIWidget::Val_animsync_property(const PPropertyValue& value)
{
	return value.CanBeType(PPropertyValue::TYPE_FLOAT);
}

bool TGUIWidget::Get_state_property(const TPCString& name)
{
	return IsState(m_pWidgetInfo->GetStateVarMask(name));
}

bool TGUIWidget::Get_state_property(int index)
{
	return IsState(m_pWidgetInfo->GetStateVarInfo(index)->m_uiMask);
}

// Without telling anyone, unlike SetState.
void TGUIWidget::Set_state_property(const TPCString& name, bool on)
{
	const unsigned int mask = m_pWidgetInfo->GetStateVarMask(name);
	m_uiState = on ? m_uiState | mask : m_uiState & ~mask;
}

void TGUIWidget::Set_state_property(int index, bool on)
{
	const unsigned int mask = m_pWidgetInfo->GetStateVarInfo(index)->m_uiMask;
	m_uiState = on ? m_uiState | mask : m_uiState & ~mask;
}

PPropertyValue TGUIWidget::Get_style_parameter(TGUIStyleParameterInfo* parameter) const
{
	return GetParameter(parameter->GetIndex());
}

void TGUIWidget::Set_style_parameter(const PPropertyValue& value, TGUIStyleParameterInfo* parameter)
{
	const TClass* type = value.GetType();
	if (type == PPropertyValue::TYPE_TLSTRING || type == &TGUITextureSection::m_sClass ||
	    type == PPropertyValue::TYPE_UNDEF)
		SetParameter(parameter->GetIndex(), value);
}

bool TGUIWidget::Val_style_parameter(const PPropertyValue&, TGUIStyleParameterInfo*)
{
	return true;
}

} // namespace Toshi
