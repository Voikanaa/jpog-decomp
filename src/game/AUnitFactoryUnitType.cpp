#include "game/AUnitFactoryUnitType.h"

#include "game/AGeomTemplate.h"
#include "game/APrim.h"
#include "game/ASteerTraits.h"
#include "game/AUnitManager.h"
#include "game/AUnitStaticData.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyName.h"
#include "ppropertyparser/PPropertyValue.h"
#include "simjpterrain/ATerrainFootprintObstructionData.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TLString;
using Toshi::TPCString;
using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

TPCString Pooled(const char* text)
{
	return Toshi::TSystem::GetCStringPool()->Get(text);
}

PPropertyName IndexedName(const char* name, int index)
{
	TCString number;
	number.Format("%i", index);
	return PPropertyName(Pooled(name), Pooled(number.GetString(0)));
}

const PProperties* GetSection(const PPropertyValue* value)
{
	return value == nullptr ? nullptr : value->GetProperties();
}

bool Read(int& value, const PPropertyValue* property)
{
	if (property == nullptr || !property->CanBeType(PPropertyValue::TYPE_INT))
		return false;
	value = property->GetInteger();
	return true;
}

bool Read(unsigned int& value, const PPropertyValue* property)
{
	int integer = 0;
	if (!Read(integer, property))
		return false;
	value = static_cast<unsigned int>(integer);
	return true;
}

bool Read(float& value, const PPropertyValue* property)
{
	if (property == nullptr || !property->CanBeType(PPropertyValue::TYPE_FLOAT))
		return false;
	value = property->GetFloat();
	return true;
}

bool Read(TLString& value, const PPropertyValue* property)
{
	if (property == nullptr || !property->CanBeType(PPropertyValue::TYPE_TLSTRING))
		return false;
	value = property->GetTLString();
	return true;
}

bool Read(TPCString& value, const PPropertyValue* property)
{
	if (property == nullptr || !property->CanBeType(PPropertyValue::TYPE_TPCSTRING))
		return false;
	value = property->GetTPCString();
	return true;
}

bool Read(TVector2& value, const PPropertyValue* property)
{
	return property != nullptr && property->CanBeType(PPropertyValue::TYPE_ARRAY) &&
	       property->GetArray()->GetTVector2(value);
}

bool Read(TVector3& value, const PPropertyValue* property)
{
	return property != nullptr && property->CanBeType(PPropertyValue::TYPE_ARRAY) &&
	       property->GetArray()->GetTVector3(value);
}

} // namespace

AUnitFactoryUnitType::AUnitFactoryUnitType()
    : m_pProperties(nullptr), m_pClass(nullptr), m_uiNumUnits(0), m_aStaticData(10, 0), m_pSteerTraits(nullptr),
      m_iNumUnitsAllowed(0), m_bBeenSelected(false), m_pCollisionTemplate(new AGeomTemplate()), m_aPrims(10, 0),
      m_apObstructions{}, m_abIsObstructionKnown{}
{
}

AUnitFactoryUnitType::~AUnitFactoryUnitType()
{
	for (int i = 0; i < m_aStaticData.GetNumElements(); ++i)
		delete m_aStaticData[i];
	delete m_pSteerTraits;
	delete m_pProperties;
	for (int i = 0; i < m_aPrims.GetNumElements(); ++i)
		delete m_aPrims[i];
	delete m_pCollisionTemplate;
	for (ATerrainFootprintObstructionData* data : m_apObstructions)
		delete data;
}

const char* AUnitFactoryUnitType::GetName() const
{
	return m_sTypeName.GetCString().GetString(0);
}

const TPCString& AUnitFactoryUnitType::GetTypeName() const
{
	return m_sTypeName;
}

const TLString& AUnitFactoryUnitType::GetScreenName() const
{
	return m_sScreenName;
}

const TClass* AUnitFactoryUnitType::GetTClass() const
{
	return m_pClass;
}

const PProperties* AUnitFactoryUnitType::GetProperties()
{
	return m_pProperties;
}

const PProperties* AUnitFactoryUnitType::GetSubSection(const PPropertyName& name)
{
	return GetSubSection(name, m_pProperties);
}

const PProperties* AUnitFactoryUnitType::GetSubSection(const char* name)
{
	return GetSubSection(PPropertyName(Pooled(name)));
}

const PProperties* AUnitFactoryUnitType::GetSubSection(const char* name, int index)
{
	return GetSubSection(IndexedName(name, index));
}

const PProperties* TSTDCALL AUnitFactoryUnitType::GetSubSection(const PPropertyName& name,
                                                                const PProperties* properties)
{
	return GetSection(properties->GetProperty(name));
}

const PProperties* TSTDCALL AUnitFactoryUnitType::GetSubSection(const char* name, const PProperties* properties)
{
	return GetSubSection(PPropertyName(Pooled(name)), properties);
}

const PProperties* TSTDCALL AUnitFactoryUnitType::GetSubSection(const char* name, int index,
                                                                const PProperties* properties)
{
	return GetSubSection(IndexedName(name, index), properties);
}

const PPropertyValue* AUnitFactoryUnitType::GetUnitAttribute(const TPCString& name, const TPCString& section)
{
	const PProperties* properties = GetSection(m_pProperties->GetProperty(section));
	return properties == nullptr ? nullptr : properties->GetProperty(name);
}

const PPropertyValue* AUnitFactoryUnitType::GetUnitAttribute(const char* name, const char* section)
{
	return GetUnitAttribute(Pooled(name), Pooled(section));
}

const PPropertyValue* TSTDCALL AUnitFactoryUnitType::GetUnitAttribute(const TPCString& name,
                                                                      const PProperties* properties)
{
	return properties->GetProperty(name);
}

const PPropertyValue* TSTDCALL AUnitFactoryUnitType::GetUnitAttribute(const char* name, const PProperties* properties)
{
	return GetUnitAttribute(Pooled(name), properties);
}

bool AUnitFactoryUnitType::GetUnitAttribute(TVector3& value, const TPCString& name, const TPCString& section)
{
	return Read(value, GetUnitAttribute(name, section));
}

bool AUnitFactoryUnitType::GetUnitAttribute(TVector3& value, const char* name, const char* section)
{
	return Read(value, GetUnitAttribute(name, section));
}

bool TSTDCALL AUnitFactoryUnitType::GetUnitAttribute(TVector3& value, const TPCString& name,
                                                     const PProperties* properties)
{
	return Read(value, GetUnitAttribute(name, properties));
}

bool TSTDCALL AUnitFactoryUnitType::GetUnitAttribute(TVector3& value, const char* name, const PProperties* properties)
{
	return Read(value, GetUnitAttribute(name, properties));
}

bool AUnitFactoryUnitType::GetUnitAttribute(TVector2& value, const TPCString& name, const TPCString& section)
{
	return Read(value, GetUnitAttribute(name, section));
}

bool AUnitFactoryUnitType::GetUnitAttribute(TVector2& value, const char* name, const char* section)
{
	return Read(value, GetUnitAttribute(name, section));
}

bool TSTDCALL AUnitFactoryUnitType::GetUnitAttribute(TVector2& value, const TPCString& name,
                                                     const PProperties* properties)
{
	return Read(value, GetUnitAttribute(name, properties));
}

bool TSTDCALL AUnitFactoryUnitType::GetUnitAttribute(TVector2& value, const char* name, const PProperties* properties)
{
	return Read(value, GetUnitAttribute(name, properties));
}

bool AUnitFactoryUnitType::GetUnitAttribute(TPCString& value, const TPCString& name, const TPCString& section)
{
	return Read(value, GetUnitAttribute(name, section));
}

bool AUnitFactoryUnitType::GetUnitAttribute(TPCString& value, const char* name, const char* section)
{
	return Read(value, GetUnitAttribute(name, section));
}

bool TSTDCALL AUnitFactoryUnitType::GetUnitAttribute(TPCString& value, const TPCString& name,
                                                     const PProperties* properties)
{
	return Read(value, GetUnitAttribute(name, properties));
}

bool TSTDCALL AUnitFactoryUnitType::GetUnitAttribute(TPCString& value, const char* name, const PProperties* properties)
{
	return Read(value, GetUnitAttribute(name, properties));
}

bool AUnitFactoryUnitType::GetUnitAttribute(TLString& value, const TPCString& name, const TPCString& section)
{
	return Read(value, GetUnitAttribute(name, section));
}

bool AUnitFactoryUnitType::GetUnitAttribute(TLString& value, const char* name, const char* section)
{
	return Read(value, GetUnitAttribute(name, section));
}

bool TSTDCALL AUnitFactoryUnitType::GetUnitAttribute(TLString& value, const TPCString& name,
                                                     const PProperties* properties)
{
	return Read(value, GetUnitAttribute(name, properties));
}

bool TSTDCALL AUnitFactoryUnitType::GetUnitAttribute(TLString& value, const char* name, const PProperties* properties)
{
	return Read(value, GetUnitAttribute(name, properties));
}

bool AUnitFactoryUnitType::GetUnitAttribute(float& value, const TPCString& name, const TPCString& section)
{
	return Read(value, GetUnitAttribute(name, section));
}

bool AUnitFactoryUnitType::GetUnitAttribute(float& value, const char* name, const char* section)
{
	return Read(value, GetUnitAttribute(name, section));
}

bool TSTDCALL AUnitFactoryUnitType::GetUnitAttribute(float& value, const TPCString& name, const PProperties* properties)
{
	return Read(value, GetUnitAttribute(name, properties));
}

bool TSTDCALL AUnitFactoryUnitType::GetUnitAttribute(float& value, const char* name, const PProperties* properties)
{
	return Read(value, GetUnitAttribute(name, properties));
}

bool AUnitFactoryUnitType::GetUnitAttribute(unsigned int& value, const TPCString& name, const TPCString& section)
{
	return Read(value, GetUnitAttribute(name, section));
}

bool AUnitFactoryUnitType::GetUnitAttribute(unsigned int& value, const char* name, const char* section)
{
	return Read(value, GetUnitAttribute(name, section));
}

bool TSTDCALL AUnitFactoryUnitType::GetUnitAttribute(unsigned int& value, const TPCString& name,
                                                     const PProperties* properties)
{
	return Read(value, GetUnitAttribute(name, properties));
}

bool TSTDCALL AUnitFactoryUnitType::GetUnitAttribute(unsigned int& value, const char* name,
                                                     const PProperties* properties)
{
	return Read(value, GetUnitAttribute(name, properties));
}

bool AUnitFactoryUnitType::GetUnitAttribute(int& value, const TPCString& name, const TPCString& section)
{
	return Read(value, GetUnitAttribute(name, section));
}

bool AUnitFactoryUnitType::GetUnitAttribute(int& value, const char* name, const char* section)
{
	return Read(value, GetUnitAttribute(name, section));
}

bool TSTDCALL AUnitFactoryUnitType::GetUnitAttribute(int& value, const TPCString& name, const PProperties* properties)
{
	return Read(value, GetUnitAttribute(name, properties));
}

bool TSTDCALL AUnitFactoryUnitType::GetUnitAttribute(int& value, const char* name, const PProperties* properties)
{
	return Read(value, GetUnitAttribute(name, properties));
}

const ASteerTraits* AUnitFactoryUnitType::GetSteerTraits() const
{
	return m_pSteerTraits;
}

const AGeomTemplate& AUnitFactoryUnitType::GetCollisionTemplate() const
{
	return *m_pCollisionTemplate;
}

int AUnitFactoryUnitType::AddUnitStaticData(AUnitStaticData* data)
{
	m_aStaticData.Push(data);
	return m_aStaticData.GetNumElements() - 1;
}

int AUnitFactoryUnitType::GetNumUnitStaticData() const
{
	return m_aStaticData.GetNumElements();
}

AUnitStaticData* AUnitFactoryUnitType::GetUnitStaticData(int index)
{
	return m_aStaticData[index];
}

const AUnitStaticData* AUnitFactoryUnitType::GetUnitStaticData(int index) const
{
	return m_aStaticData[index];
}

int AUnitFactoryUnitType::FindUnitStaticDataIndex(const TClass* dataClass)
{
	for (int i = 0; i < m_aStaticData.GetNumElements(); ++i)
	{
		if (m_aStaticData[i]->GetClass().IsExactly(*dataClass))
			return i;
	}
	return -1;
}

unsigned int AUnitFactoryUnitType::GetNumUnits() const
{
	return m_uiNumUnits;
}

int AUnitFactoryUnitType::GetNumUnitsAllowed() const
{
	return m_iNumUnitsAllowed;
}

void AUnitFactoryUnitType::IncrUnitCount()
{
	++m_uiNumUnits;
}

void AUnitFactoryUnitType::DecrUnitCount()
{
	--m_uiNumUnits;
}

void AUnitFactoryUnitType::ReassignUnitCountIdentifiers()
{
	unsigned int identifier = 0;
	const auto& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
	{
		if (!unit->IsDying() && unit->GetTypeInfo() == this)
			unit->SetUnitCountIdentifier(++identifier);
	}
}

bool AUnitFactoryUnitType::BeenSelected()
{
	return m_bBeenSelected;
}

void AUnitFactoryUnitType::SetSelectedFlag()
{
	m_bBeenSelected = true;
}

void AUnitFactoryUnitType::ClearSelectedFlag()
{
	m_bBeenSelected = false;
}

ATerrainFootprintObstructionData* AUnitFactoryUnitType::GetTerrainFootprintObstructionData(int direction)
{
	return m_apObstructions[direction];
}

void AUnitFactoryUnitType::SetTerrainFootprintObstructionData(int direction, ATerrainFootprintObstructionData* data)
{
	m_apObstructions[direction] = data;
	m_abIsObstructionKnown[direction] = true;
}

bool AUnitFactoryUnitType::HaveCalcTerrainFootprintObstructionData(int direction)
{
	return m_abIsObstructionKnown[direction];
}
