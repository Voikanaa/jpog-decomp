#include "game/AInteriorNetworkData.h"

#include "game/AInteriorPathData.h"
#include "game/AUnitFactoryUnitType.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TObject;
using Toshi::TPCString;

JPOG_DEFINE_CLASS(AInteriorNetworkData, AUnitStaticData)

AInteriorNetworkData::AInteriorNetworkData() = default;

AInteriorNetworkData::~AInteriorNetworkData()
{
	for (int i = 0; i < m_iNumPaths; ++i)
		delete m_apPaths[i];
	delete[] m_apPaths;
}

void AInteriorNetworkData::Create(AUnitBuilding& building, int number, const PProperties* properties)
{
	m_iNumber = number;
	TPCString name;
	if (AUnitFactoryUnitType::GetUnitAttribute(name, "Name", properties))
		m_eType = jpog::FindNetworkType(name.GetCString().GetString(0));

	AUnitFactoryUnitType::GetUnitAttribute(m_iNumPaths, "NumPaths", properties);
	m_apPaths = new AInteriorPathData*[m_iNumPaths]();
	for (int i = 0; i < m_iNumPaths; ++i)
	{
		const PProperties* section = AUnitFactoryUnitType::GetSubSection("Path", i, properties);
		TCString className("AInteriorPath");
		if (AUnitFactoryUnitType::GetUnitAttribute(name, "Type", section))
			className = name.GetCString();
		if (className == "special")
			className = "AInteriorSpecialPath";
		className += "Data";
		const TClass* type = TClass::Find(className.GetString(0), &AInteriorPathData::m_sClass);
		if (!type)
			type = &AInteriorPathData::m_sClass;
		m_apPaths[i] = static_cast<AInteriorPathData*>(type->CreateObject());
		m_apPaths[i]->Create(building, section, number, m_eType, i, m_iNumPaths);
	}
}

int AInteriorNetworkData::GetNumPaths()
{
	return m_iNumPaths;
}

AInteriorPathData* AInteriorNetworkData::GetPathData(int index)
{
	return m_apPaths[index];
}

int AInteriorNetworkData::GetNetworkNumber() const
{
	return m_iNumber;
}

AInteriorNetworkNames::NetworkTypes AInteriorNetworkData::GetNetworkType() const
{
	return m_eType;
}
