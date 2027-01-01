#include "toshi/gui/TGUIWindow.h"

#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyName.h"
#include "toshi/gui/TGUIInterface.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

#include <functional>

namespace Toshi
{

JPOG_DEFINE_CLASS_COMMON(TGUIWindow, TGUIWidget)

TGUIWidgetInfo* TGUIWindow::ms_widget_info = nullptr;
TArray<TGUIPropertySpec*>* TGUIWindow::ms_oPropertySet = nullptr;
TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* TGUIWindow::ms_oPropertySetOrdered = nullptr;

namespace
{

TPCString g_oFocusMap;
TPCString g_oDefaultFocus;
TPCString g_oStateSlaves;

TCString GetPrefix(const TGUIWindow& window)
{
	return TCString("TGUIWindow '") + window.GetName().GetCString() + "': ";
}

} // namespace

int TGUIWindow::Neighbour::Comparator::Compare(const Neighbour& a, const Neighbour& b)
{
	if (a.m_pWidget != b.m_pWidget)
		return std::less<>()(a.m_pWidget, b.m_pWidget) ? -1 : 1;
	return a.m_eDirection - b.m_eDirection;
}

TObject* TGUIWindow::CreateObject()
{
	return nullptr;
}

TObject* TGUIWindow::CreateObjectInPlace(void*)
{
	return nullptr;
}

void TGUIWindow::InitialiseStatic()
{
	TCStringPool* pool = TSystem::GetCStringPool();
	g_oFocusMap = pool->Get("focusmap");
	g_oDefaultFocus = pool->Get("default_focus");
	g_oStateSlaves = pool->Get("stateslaves");

	ms_oPropertySet = new PropertySet(4, 0);
	ms_oPropertySetOrdered = new OrderedPropertySet(4);
	// With copies of those of all widgets.
	for (int i = 0; i < TGUIWidget::ms_oPropertySet->GetNumElements(); ++i)
	{
		TGUIPropertySpec* spec = (*TGUIWidget::ms_oPropertySet)[i]->Clone();
		ms_oPropertySet->Push(spec);
		ms_oPropertySetOrdered->Insert(spec);
	}
	using Set = void (TGUIWindow::*)(const PPropertyValue&);
	using Get = PPropertyValue (TGUIWindow::*)() const;
	const Set set = &TGUIWindow::Set_default_focus_property;
	const Get get = &TGUIWindow::Get_default_focus_property;
	auto* spec = new TGUIPropertySpecSimple(g_oDefaultFocus, static_cast<TGUIPropertySpecSimple::SetFunction>(set),
	                                        static_cast<TGUIPropertySpecSimple::GetFunction>(get),
	                                        PPropertyValue::TYPE_TPCSTRING, false, &m_sClass, 0);
	ms_oPropertySet->Push(spec);
	ms_oPropertySetOrdered->Insert(spec);

	ms_widget_info = new TGUIWidgetInfo();
	ms_widget_info->GetComponentNameSet().Push(pool->Get("background"));
	ms_widget_info->GetComponentNameSet().Push(pool->Get("border"));
	ms_widget_info->SetWidgetName(pool->Get("TGUIWindow"));
	ms_widget_info->SetWidgetLabel(pool->Get("Window"));
	ms_widget_info->SetProperties(ms_oPropertySetOrdered);
	ms_widget_info->AddStateVars(TGUIWidget::ms_widget_info->GetStateVarSet());
	ms_widget_info->SetConcrete(false);
	TGUIInterface::AddWidgetClass(*ms_widget_info);

	// TGUIWidget deletes them.
	const char* const directions[NEIGHBOUR_COUNT] = {"North", "East", "South", "West", "Previous", "Next"};
	ms_paDirectionName = new TPCString[NEIGHBOUR_COUNT];
	for (int i = 0; i < NEIGHBOUR_COUNT; ++i)
		ms_paDirectionName[i] = pool->Get(directions[i]);
}

void TGUIWindow::DeinitialiseStatic()
{
	delete ms_widget_info;
	ms_widget_info = nullptr;
	for (int i = 0; i < ms_oPropertySet->GetNumElements(); ++i)
		delete (*ms_oPropertySet)[i];
	delete ms_oPropertySet;
	delete ms_oPropertySetOrdered;
	ms_oPropertySet = nullptr;
	ms_oPropertySetOrdered = nullptr;
}

TGUIWindow::TGUIWindow()
{
}

// The copy refers to its own children, which are found by their names. The original also keeps the other window's
// neighbours.
TGUIWindow::TGUIWindow(const TGUIWindow& other) : TGUIWidget(other)
{
	if (other.m_pDefaultFocus != nullptr)
		m_pDefaultFocus = FindNamedChild(other.m_pDefaultFocus->GetName());
	for (int i = 0; i < other.m_oFocusMap.Count(); ++i)
	{
		const Neighbour& from = other.m_oFocusMap[i].first;
		const TPCString& fromName = from.m_pWidget->GetName();
		const TPCString& toName = other.m_oFocusMap[i].second->GetName();
		if (fromName.IsEmpty())
			GetInterface()->Error(GetPrefix(*this) + "Source widget has no name!");
		else if (toName.IsEmpty())
			GetInterface()->Error(GetPrefix(*this) + GetDirectionName(from.m_eDirection).GetCString() +
			                      " neighbour of widget '" + fromName.GetCString() + "' does not have a name!");
		else
			SetFocusNeighbour(FindNamedChild(fromName), from.m_eDirection, FindNamedChild(toName));
	}
	RecurseTree(nullptr, nullptr, clone_stateslaves_callback, this);
}

TGUIWindow::~TGUIWindow()
{
	// While this is still a window, as the children tell it.
	DeleteAllWidgets();
}

bool TGUIWindow::Deserialise(const PProperties* properties)
{
	if (!TGUIWidget::Deserialise(properties))
		return false;
	if (const PPropertyValue* focus = properties->GetProperty(g_oDefaultFocus))
	{
		if (!focus->IsType(PPropertyValue::TYPE_TPCSTRING))
		{
			GetInterface()->Error(TCString("Incorrect type for property 'default_focus'"));
			return false;
		}
		Set_default_focus_property(*focus);
	}
	return DeserialiseFocusMap(properties) && DeserialiseStateSlaves(properties);
}

bool TGUIWindow::Serialise(PProperties* properties)
{
	if (!TGUIWidget::Serialise(properties))
		return false;
	if (m_pDefaultFocus != nullptr)
		properties->PutProperty(g_oDefaultFocus, PPropertyValue(m_pDefaultFocus->GetName()));
	if (!SerialiseFocusMap(properties))
		return false;
	auto* slaves = new PProperties(properties);
	const PPropertyValue value(slaves); // deletes them if they aren't used
	// This writes the window's own twice, as filters are called twice for the root.
	RecurseTree(nullptr, nullptr, serialise_stateslaves_callback, slaves);
	if (!slaves->IsEmpty())
	{
		slaves->Sort();
		properties->PutProperty(g_oStateSlaves, value);
	}
	return true;
}

// Names of neighbours by widget and direction ("widget.North"). Errors don't stop it.
bool TGUIWindow::DeserialiseFocusMap(const PProperties* properties)
{
	const PPropertyValue* map = GetOptionalProperty(properties, g_oFocusMap, PPropertyValue::TYPE_PROPS);
	if (map == nullptr)
		return true;
	const PProperties& entries = *map->GetProperties();
	for (auto entry = entries.Begin(); entry != entries.End(); ++entry)
	{
		const TPCString& widgetName = entry->GetName().GetName();
		const TPCString& directionName = entry->GetName().GetSubName();
		const auto error = [&](const TCString& message) { GetInterface()->Error(GetPrefix(*this) + message); };

		Neighbour from;
		from.m_pWidget = FindNamedChild(widgetName);
		if (from.m_pWidget == nullptr)
		{
			error(TCString("Unknown widget '") + widgetName.GetCString() + "' found in focusmap!");
			continue;
		}
		const TCString child = TCString("Child widget '") + widgetName.GetCString() + "' has ";
		from.m_eDirection = GetDirectionEnum(directionName);
		if (from.m_eDirection == NEIGHBOUR_COUNT)
		{
			error(child + "illegal neighbour direction '" + directionName.GetCString() + "' in focusmap!");
			continue;
		}
		if (!entry->GetValue()->IsType(PPropertyValue::TYPE_TPCSTRING))
		{
			error(child + "illegal neighbour type in focusmap!");
			continue;
		}
		const TPCString& neighbourName = entry->GetValue()->GetTPCString();
		TGUIWidget* neighbour = FindNamedChild(neighbourName);
		if (neighbour == nullptr)
			error(child + "unknown neighbour '" + neighbourName.GetCString() + "' in direction '" +
			      directionName.GetCString() + "' in focusmap!");
		else
			m_oFocusMap.Insert(from, neighbour);
	}
	return true;
}

bool TGUIWindow::SerialiseFocusMap(PProperties* properties)
{
	auto* entries = new PProperties();
	properties->PutProperty(g_oFocusMap, PPropertyValue(entries));
	for (int i = 0; i < m_oFocusMap.Count(); ++i)
	{
		const Neighbour& from = m_oFocusMap[i].first;
		const TPCString& fromName = from.m_pWidget->GetName();
		const TPCString& toName = m_oFocusMap[i].second->GetName();
		if (fromName.IsEmpty())
			GetInterface()->Error(GetPrefix(*this) + "Source widget has no name!");
		else if (toName.IsEmpty())
			GetInterface()->Error(GetPrefix(*this) + GetDirectionName(from.m_eDirection).GetCString() +
			                      " neighbour of widget '" + fromName.GetCString() + "' does not have a name!");
		else
			entries->PutProperty(fromName, GetDirectionName(from.m_eDirection), PPropertyValue(toName));
	}
	entries->Sort();
	return true;
}

// Names of states, or lists of them, by master and slave ("master.slave"). Errors don't stop it.
bool TGUIWindow::DeserialiseStateSlaves(const PProperties* properties)
{
	const PPropertyValue* slaves = GetOptionalProperty(properties, g_oStateSlaves, PPropertyValue::TYPE_PROPS);
	if (slaves == nullptr)
		return true;
	const PProperties& entries = *slaves->GetProperties();
	for (auto entry = entries.Begin(); entry != entries.End(); ++entry)
	{
		const auto find = [this](const TPCString& name) { return name == GetName() ? this : FindNamedChild(name); };
		const TPCString& masterName = entry->GetName().GetName();
		const TPCString& slaveName = entry->GetName().GetSubName();
		TGUIWidget* const master = find(masterName);
		TGUIWidget* const slave = find(slaveName);
		if (master == nullptr || slave == nullptr)
		{
			const TPCString& unknown = master == nullptr ? masterName : slaveName;
			GetInterface()->Error(
			    TCString("TGUIWidget: Unknown child widget '") + unknown.GetCString() +
			    (master == nullptr ? "' given for master of state slave" : "' given for slave of state master"));
			continue;
		}

		unsigned int mask = 0;
		const auto addState = [&](const PPropertyValue& state)
		{
			if (!state.IsType(PPropertyValue::TYPE_TPCSTRING))
			{
				GetInterface()->Error(TCString("TGUIWidget: Incorrect type of 'stateslave' property"));
				return;
			}
			const unsigned int bit = master->GetWidgetInfo()->GetStateVarMask(state.GetTPCString());
			if (bit == 0)
				GetInterface()->Error(TCString("TGUIWidget: Unknown state '") + state.GetTPCString().GetCString() +
				                      "' for state slave");
			mask |= bit;
		};
		const PPropertyValue& value = *entry->GetValue();
		if (value.IsType(PPropertyValue::TYPE_ARRAY))
		{
			const TArray<PPropertyValue>& states = value.GetArray()->GetValues();
			for (int i = 0; i < states.GetNumElements(); ++i)
				addState(states[i]);
		}
		else
			addState(value);
		if (mask != 0)
			master->AddStateSlave(slave, mask);
	}
	return true;
}

// Points the copies of a widget's slaves at the window's own children.
bool TGUIWindow::clone_stateslaves_callback(TGUIWidget* widget, void* window)
{
	auto* const self = static_cast<TGUIWindow*>(window);
	TDList<StateSlaveInfo>& slaves = widget->GetStateSlaveList();
	StateSlaveInfo* next;
	for (StateSlaveInfo* slave = slaves.Head(); slave != nullptr; slave = next)
	{
		next = slaves.Next(slave);
		const TPCString& name = slave->m_pWidget->GetName();
		TGUIWidget* const copy = name == self->GetName() ? self : self->FindNamedChild(name);
		if (copy != nullptr)
			slave->m_pWidget = copy;
		else // the original keeps a null pointer, and crashes later
		{
			slaves.Remove(slave);
			delete slave;
		}
	}
	return true;
}

bool TGUIWindow::serialise_stateslaves_callback(TGUIWidget* widget, void* properties)
{
	TDList<StateSlaveInfo>& slaves = widget->GetStateSlaveList();
	if (slaves.IsEmpty())
		return true;
	TGUIInterface* const interface_ = widget->GetInterface();
	if (widget->GetName().IsEmpty())
	{
		interface_->Error(TCString("TGUIWindow: Can't store slave states of widget without a name!"));
		return true;
	}
	for (StateSlaveInfo* slave = slaves.Head(); slave != nullptr; slave = slaves.Next(slave))
	{
		if (slave->m_pWidget->GetName().IsEmpty())
		{
			interface_->Error(TCString("TGUIWindow: Can't store slave widget without a name!"));
			continue;
		}
		auto* states = new PPropertyValueArray();
		const PPropertyValue value(states);
		const TGUIWidgetInfo* info = slave->m_pWidget->GetWidgetInfo();
		for (int i = 0; i < info->GetStateVarCount(); ++i)
		{
			if ((slave->m_uiMask & info->GetStateVarInfo(i)->m_uiMask) != 0)
				states->GetValues().Push(PPropertyValue(info->GetStateVarInfo(i)->m_oName));
		}
		static_cast<PProperties*>(properties)->PutProperty(widget->GetName(), slave->m_pWidget->GetName(), value);
	}
	return true;
}

const TArray<TGUIPropertySpec*>* TGUIWindow::GetPropertyInfoSet() const
{
	return ms_oPropertySet;
}

const TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* TGUIWindow::GetPropertyInfoOrderedSet() const
{
	return ms_oPropertySetOrdered;
}

bool TGUIWindow::AcceptsFocus() const
{
	return m_pDefaultFocus != nullptr;
}

void TGUIWindow::NotifyDescendantRemoval(TGUIWidget* widget)
{
	if (widget == m_pLastFocus)
		m_pLastFocus = nullptr;
	if (widget == m_pDefaultFocus)
		m_pDefaultFocus = nullptr;
	for (int i = m_oFocusMap.Count() - 1; i >= 0; --i)
	{
		if (m_oFocusMap[i].first.m_pWidget == widget || m_oFocusMap[i].second == widget)
			m_oFocusMap.RemoveAt(i);
	}
	TGUIWidget::NotifyDescendantRemoval(widget);
}

void TGUIWindow::NotifyFocusLost(TGUIWidget* to, TGUIWidget* from)
{
	m_pLastFocus = from;
	TGUIWidget::NotifyFocusLost(to, from);
}

void TGUIWindow::NotifyFocusGained(TGUIWidget* to, TGUIWidget* from)
{
	TGUIWidget::NotifyFocusGained(to, from);
}

// Doesn't tell the parent, unlike other widgets.
void TGUIWindow::NotifyParentChange(TGUIWidget* parent)
{
	if (parent != nullptr)
		m_pLastFocus = m_pDefaultFocus;
}

TGUIWidget* TGUIWindow::GetAutoFocus()
{
	for (TGUIWidget* widget : {m_pLastFocus, m_pDefaultFocus})
	{
		if (widget != nullptr && widget->AcceptsFocus() && widget->CanFocus())
			return widget;
	}
	if (m_pDefaultFocus != nullptr)
	{
		for (const NeighbourDirection direction : {NEIGHBOUR_DOWN, NEIGHBOUR_UP, NEIGHBOUR_RIGHT, NEIGHBOUR_LEFT})
		{
			if (TGUIWidget* widget = FindFocusNeighbour(m_pDefaultFocus, direction))
				return widget;
		}
	}
	return this;
}

const TGUIWidgetInfo* TGUIWindow::GetStaticWidgetInfo()
{
	return ms_widget_info;
}

TGUIWidget* TGUIWindow::GetDefaultFocus() const
{
	return m_pDefaultFocus;
}

void TGUIWindow::SetDefaultFocus(TGUIWidget* widget)
{
	m_pDefaultFocus = widget;
	m_pLastFocus = widget;
}

TGUIWidget* TGUIWindow::GetFocusNeighbour(TGUIWidget* widget, NeighbourDirection direction) const
{
	Neighbour from;
	from.m_pWidget = widget;
	from.m_eDirection = direction;
	const int index = m_oFocusMap.FindFirst(from);
	return index != -1 ? m_oFocusMap[index].second : nullptr;
}

void TGUIWindow::SetFocusNeighbour(TGUIWidget* widget, NeighbourDirection direction, TGUIWidget* neighbour)
{
	Neighbour from;
	from.m_pWidget = widget;
	from.m_eDirection = direction;
	const int index = m_oFocusMap.FindFirst(from);
	if (index == -1)
	{
		if (neighbour != nullptr)
			m_oFocusMap.Insert(from, neighbour);
	}
	else if (neighbour != nullptr)
		m_oFocusMap[index].second = neighbour;
	else
		m_oFocusMap.RemoveAt(index);
}

TGUIWidget* TGUIWindow::FindFocusNeighbour(TGUIWidget* widget, NeighbourDirection direction) const
{
	constexpr int MAX_STEPS = 32; // neighbours can form a circle
	TGUIWidget* neighbour = GetFocusNeighbour(widget, direction);
	for (int i = 0; i < MAX_STEPS && neighbour != nullptr && neighbour != widget; ++i)
	{
		if (neighbour->AcceptsFocus() && neighbour->CanFocus())
			return neighbour;
		neighbour = GetFocusNeighbour(neighbour, direction);
	}
	return nullptr;
}

PPropertyValue TGUIWindow::Get_default_focus_property() const
{
	return PPropertyValue(m_pDefaultFocus != nullptr ? m_pDefaultFocus->GetName() : TPCString());
}

void TGUIWindow::Set_default_focus_property(const PPropertyValue& value)
{
	m_pDefaultFocus = FindNamedChild(value.GetTPCString());
}

// Quirk `gui-default-focus`: wants a number, so no name is valid. The original then takes the number for the address of
// a name, which only works for 0, no name.
bool TGUIWindow::Val_default_focus_property(const PPropertyValue& value)
{
	return value.CanBeType(PPropertyValue::TYPE_INT) && value.GetInteger() == 0;
}

} // namespace Toshi
