#include "toshi/gui/TGUIWidgetInfo.h"

#include "toshi/kernel/TObject.h"
#include "toshi/kernel/TSystem.h"

namespace Toshi
{

TGUIWidgetInfo::TGUIWidgetInfo() : m_oComponentNames(4, 0), m_oStateVars(10)
{
}

// The copy isn't in the list; the original copies the links too.
TGUIWidgetInfo::TGUIWidgetInfo(const TGUIWidgetInfo& other) : TGUIWidgetInfo()
{
	*this = other;
}

TGUIWidgetInfo::~TGUIWidgetInfo()
{
	if (List() != nullptr)
		List()->Remove(this);
}

TGUIWidgetInfo& TGUIWidgetInfo::operator=(const TGUIWidgetInfo& other)
{
	m_oName = other.m_oName;
	m_oLabel = other.m_oLabel;
	m_pClass = other.m_pClass;
	m_oComponentNames = other.m_oComponentNames;
	m_oStateVars = other.m_oStateVars;
	m_pProperties = other.m_pProperties;
	m_uiInputActions = other.m_uiInputActions;
	m_bConcrete = other.m_bConcrete;
	m_iInstanceCount = other.m_iInstanceCount;
	return *this;
}

const TPCString& TGUIWidgetInfo::GetWidgetName() const
{
	return m_oName;
}

void TGUIWidgetInfo::SetWidgetName(const TPCString& name)
{
	m_oName = name;
	m_pClass = TClass::Find(name.GetCString().GetString(0), nullptr);
}

const TPCString& TGUIWidgetInfo::GetWidgetLabel() const
{
	return m_oLabel;
}

void TGUIWidgetInfo::SetWidgetLabel(const TPCString& label)
{
	m_oLabel = label;
}

const TClass* TGUIWidgetInfo::GetTClass() const
{
	return m_pClass;
}

bool TGUIWidgetInfo::IsConcrete() const
{
	return m_bConcrete;
}

void TGUIWidgetInfo::SetConcrete(bool concrete)
{
	m_bConcrete = concrete;
}

int TGUIWidgetInfo::GetComponentCount() const
{
	return m_oComponentNames.GetNumElements();
}

const TPCString& TGUIWidgetInfo::GetComponentName(int index) const
{
	return m_oComponentNames[index];
}

int TGUIWidgetInfo::GetComponentIndex(const TPCString& name) const
{
	return m_oComponentNames.Find(name);
}

TArray<TPCString>& TGUIWidgetInfo::GetComponentNameSet()
{
	return m_oComponentNames;
}

int TGUIWidgetInfo::GetStateVarCount() const
{
	return m_oStateVars.GetNumElements();
}

const TGUIStateVarInfo* TGUIWidgetInfo::GetStateVarInfo(int index) const
{
	return &m_oStateVars[index];
}

const TGUIStateVarInfo* TGUIWidgetInfo::GetStateVarInfo(const TPCString& name) const
{
	for (int i = 0; i < m_oStateVars.GetNumElements(); ++i)
	{
		if (m_oStateVars[i].m_oName == name)
			return &m_oStateVars[i];
	}
	return nullptr;
}

unsigned int TGUIWidgetInfo::GetStateVarMask(const TPCString& name) const
{
	const TGUIStateVarInfo* info = GetStateVarInfo(name);
	return info != nullptr ? info->m_uiMask : 0;
}

TSortedArray<TGUIStateVarInfo, TGUIStateVarInfo::Comparator>& TGUIWidgetInfo::GetStateVarSet()
{
	return m_oStateVars;
}

void TGUIWidgetInfo::AddStateVars(const TSortedArray<TGUIStateVarInfo, TGUIStateVarInfo::Comparator>& vars)
{
	for (int i = 0; i < vars.GetNumElements(); ++i)
		m_oStateVars.Insert(vars[i]);
}

TPCString TGUIWidgetInfo::GetStateExpression(unsigned int mask, unsigned int value) const
{
	if (mask == 0)
		return TSystem::GetCStringPool()->Get("default");
	TCString text;
	bool first = true;
	for (int i = 0; i < m_oStateVars.GetNumElements(); ++i)
	{
		const TGUIStateVarInfo& info = m_oStateVars[i];
		if ((mask & info.m_uiMask) == 0)
			continue;
		if (!first)
			text += " and ";
		if ((value & info.m_uiMask) == 0)
			text += "not ";
		text += info.m_oName.GetCString().GetString(0);
		first = false;
	}
	return TSystem::GetCStringPool()->Get(text);
}

TPCString TGUIWidgetInfo::GetStateExpression(TGUIStateRule rule) const
{
	return GetStateExpression(rule.m_uiMask, rule.m_uiValue);
}

unsigned int TGUIWidgetInfo::GetInputActions() const
{
	return m_uiInputActions;
}

void TGUIWidgetInfo::AddInputAction(unsigned int actions)
{
	m_uiInputActions |= actions;
}

int TGUIWidgetInfo::GetInstanceCount() const
{
	return m_iInstanceCount;
}

void TGUIWidgetInfo::AddInstance()
{
	++m_iInstanceCount;
}

void TGUIWidgetInfo::DelInstance()
{
	--m_iInstanceCount;
}

void TGUIWidgetInfo::SetProperties(TSortedArray<TGUIPropertySpec*, TGUIPropertySpec::Comparator>* properties)
{
	m_pProperties = properties;
}

int TGUIWidgetInfo::GetPropertyCount() const
{
	return m_pProperties->GetNumElements();
}

const TGUIPropertySpec* TGUIWidgetInfo::GetPropertyInfo(int index) const
{
	return (*m_pProperties)[index];
}

const TGUIPropertySpec* TGUIWidgetInfo::GetPropertyInfo(const TPCString& name) const
{
	TGUIPropertySpecSimple key(name);
	const int index = m_pProperties->Find(&key);
	return index != -1 ? (*m_pProperties)[index] : nullptr;
}

} // namespace Toshi
