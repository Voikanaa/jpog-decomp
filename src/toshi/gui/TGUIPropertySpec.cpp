#include "toshi/gui/TGUIPropertySpec.h"

#include "toshi/gui/TGUIDeserialisable.h"
#include "toshi/kernel/TSystem.h"

#include <cstddef>

namespace Toshi
{

TGUIPropertySpec::TGUIPropertySpec(const TPCString& name) : m_pType(PPropertyValue::TYPE_UNDEF), m_oName(name)
{
}

TGUIPropertySpec::TGUIPropertySpec(const TPCString& name, const TClass* type, bool autoInstall, const TClass* source,
                                   int sortHint)
    : m_pType(type), m_oName(name), m_bAutoInstall(autoInstall), m_pSourceClass(source), m_iSortHint(sortHint)
{
}

TGUIPropertySpec::TGUIPropertySpec(const TPCString& name, const TClass* type, bool autoInstall, const TClass* source,
                                   int sortHint, const TClass* baseClass)
    : TGUIPropertySpec(name, type, autoInstall, source, sortHint)
{
	m_eKind = KIND_CLASS_NAME;
	m_pBaseClass = baseClass;
}

TGUIPropertySpec::TGUIPropertySpec(const TPCString& name, const TClass* type, bool autoInstall, const TClass* source,
                                   int sortHint, int enumCount, const char* const* enumNames)
    : TGUIPropertySpec(name, type, autoInstall, source, sortHint)
{
	m_eKind = KIND_ENUMERATED;
	m_iEnumCount = enumCount;
	m_aEnumNames = new TPCString[static_cast<std::size_t>(enumCount)];
	for (int i = 0; i < enumCount; ++i)
		m_aEnumNames[i] = TSystem::GetCStringPool()->Get(enumNames[i]);
}

// Quirk `gui-property-sort`: the original leaves the sort hint undefined.
TGUIPropertySpec::TGUIPropertySpec(const TGUIPropertySpec& other) : TGUIPropertySpec(other.m_oName)
{
	m_eKind = other.m_eKind;
	*this = other;
}

TGUIPropertySpec::~TGUIPropertySpec()
{
	delete[] m_aEnumNames;
}

// Quirk `gui-property-kind`: a simple one stays simple. The original also keeps the other kinds, and then takes the
// names for the class or the other way round; here those get the new kind.
TGUIPropertySpec& TGUIPropertySpec::operator=(const TGUIPropertySpec& other)
{
	if (this == &other)
		return *this;
	m_pType = other.m_pType;
	m_oName = other.m_oName;
	m_bAutoInstall = other.m_bAutoInstall;
	m_pSourceClass = other.m_pSourceClass;
	m_iSortHint = other.m_iSortHint;
	if (m_eKind != other.m_eKind && (m_eKind == KIND_PLAIN || other.m_eKind == KIND_PLAIN))
		return *this;
	delete[] m_aEnumNames;
	m_aEnumNames = nullptr;
	m_eKind = other.m_eKind;
	if (m_eKind == KIND_ENUMERATED)
	{
		m_iEnumCount = other.m_iEnumCount;
		m_aEnumNames = new TPCString[static_cast<std::size_t>(m_iEnumCount)];
		for (int i = 0; i < m_iEnumCount; ++i)
			m_aEnumNames[i] = other.m_aEnumNames[i];
	}
	else
		m_pBaseClass = other.m_pBaseClass;
	return *this;
}

bool TGUIPropertySpec::operator==(const TGUIPropertySpec& other)
{
	return m_oName == other.m_oName;
}

const TPCString& TGUIPropertySpec::GetName() const
{
	return m_oName;
}

void TGUIPropertySpec::SetName(const TPCString& name)
{
	m_oName = name;
}

const TClass* TGUIPropertySpec::GetType() const
{
	return m_pType;
}

void TGUIPropertySpec::SetType(const TClass* type)
{
	m_pType = type;
}

bool TGUIPropertySpec::AllowsAutoInstall() const
{
	return m_bAutoInstall;
}

const TClass* TGUIPropertySpec::GetSourceClass() const
{
	return m_pSourceClass;
}

int TGUIPropertySpec::GetSortHint() const
{
	return m_iSortHint;
}

bool TGUIPropertySpec::IsEnumerated() const
{
	return m_eKind == KIND_ENUMERATED && m_iEnumCount > 0;
}

int TGUIPropertySpec::GetEnumCount() const
{
	return m_eKind == KIND_ENUMERATED ? m_iEnumCount : 0;
}

const TPCString& TGUIPropertySpec::GetEnumName(int value) const
{
	return m_aEnumNames[value];
}

int TGUIPropertySpec::GetEnumValue(const TPCString& name) const
{
	for (int i = 0; i < GetEnumCount(); ++i)
	{
		if (m_aEnumNames[i] == name)
			return i;
	}
	return -1;
}

bool TGUIPropertySpec::IsClassName() const
{
	return m_eKind == KIND_CLASS_NAME;
}

const TClass* TGUIPropertySpec::GetBaseClass() const
{
	return IsClassName() ? m_pBaseClass : nullptr;
}

TGUIPropertySpecSimple::TGUIPropertySpecSimple(const TPCString& name) : TGUIPropertySpec(name)
{
}

TGUIPropertySpecSimple::TGUIPropertySpecSimple(const TPCString& name, SetFunction set, GetFunction get,
                                               const TClass* type, bool autoInstall, const TClass* source, int sortHint)
    : TGUIPropertySpec(name, type, autoInstall, source, sortHint), m_fnSet(set), m_fnGet(get)
{
}

TGUIPropertySpecSimple::TGUIPropertySpecSimple(const TPCString& name, SetFunction set, GetFunction get,
                                               const TClass* type, bool autoInstall, const TClass* source, int sortHint,
                                               const TClass* baseClass)
    : TGUIPropertySpec(name, type, autoInstall, source, sortHint, baseClass), m_fnSet(set), m_fnGet(get)
{
}

TGUIPropertySpecSimple::TGUIPropertySpecSimple(const TPCString& name, SetFunction set, GetFunction get,
                                               const TClass* type, bool autoInstall, const TClass* source, int sortHint,
                                               int enumCount, const char* const* enumNames)
    : TGUIPropertySpec(name, type, autoInstall, source, sortHint, enumCount, enumNames), m_fnSet(set), m_fnGet(get)
{
}

TGUIPropertySpecSimple::TGUIPropertySpecSimple(const TGUIPropertySpecSimple& other) = default;

TGUIPropertySpecSimple::~TGUIPropertySpecSimple()
{
}

TGUIPropertySpecSimple& TGUIPropertySpecSimple::operator=(const TGUIPropertySpecSimple& other) = default;

TGUIPropertySpecSimple* TGUIPropertySpecSimple::Clone() const
{
	return new TGUIPropertySpecSimple(*this);
}

void TGUIPropertySpecSimple::set(TGUIDeserialisable* object, const PPropertyValue& value) const
{
	(object->*m_fnSet)(value);
}

PPropertyValue TGUIPropertySpecSimple::get(const TGUIDeserialisable* object) const
{
	return (object->*m_fnGet)();
}

bool TGUIPropertySpecSimple::validate(const TGUIDeserialisable* object, const PPropertyValue& value) const
{
	return m_fnValidate == nullptr || (object->*m_fnValidate)(value);
}

} // namespace Toshi
