#include "game/AInteriorNetwork.h"

#include "game/AInteriorNetworkData.h"
#include "game/AInteriorPath.h"
#include "game/AInteriorPathData.h"
#include "game/ASaveData.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

namespace
{

AInteriorNetworkData* FindNetworkData(AUnitFactoryUnitType& unitType, int number)
{
	for (int i = 0; i < unitType.GetNumUnitStaticData(); ++i)
	{
		AUnitStaticData* data = unitType.GetUnitStaticData(i);
		if (data->IsExactly(AInteriorNetworkData::m_sClass) &&
		    static_cast<AInteriorNetworkData*>(data)->GetNetworkNumber() == number)
			return static_cast<AInteriorNetworkData*>(data);
	}
	return nullptr;
}

} // namespace

JPOG_DEFINE_CLASS(AInteriorNetwork, TObject)

AInteriorNetwork::AInteriorNetwork() = default;

AInteriorNetwork::~AInteriorNetwork()
{
	for (int i = 0; i < m_iNumPaths; ++i)
		delete m_apPaths[i];
	delete[] m_apPaths;
}

void AInteriorNetwork::Create(AUnitBuilding& building, int number, const PProperties* properties)
{
	AUnitFactoryUnitType& unitType = *building.GetTypeInfo();
	m_pData = FindNetworkData(unitType, number);
	if (!m_pData)
	{
		m_pData = new AInteriorNetworkData;
		m_pData->Create(building, number, properties);
		unitType.AddUnitStaticData(m_pData);
	}
	m_eType = m_pData->GetNetworkType();
	CreatePathArray(m_pData->GetNumPaths());
	for (int i = 0; i < m_iNumPaths; ++i)
	{
		AInteriorPathData* data = m_pData->GetPathData(i);
		m_apPaths[i] = static_cast<AInteriorPath*>(data->GetPathClass().CreateObject());
		m_apPaths[i]->Create(building, data);
	}
}

bool AInteriorNetwork::Serialise(ASaveData& data)
{
	for (int i = 0; i < m_iNumPaths; ++i)
	{
		data.StartSubSection("InteriorPath");
		m_apPaths[i]->Serialise(data);
		data.EndSubSection("InteriorPath");
	}
	return true;
}

bool AInteriorNetwork::Deserialise(ASaveData& data)
{
	for (int i = 0; i < m_iNumPaths; ++i)
	{
		data.StartSubSection("InteriorPath");
		m_apPaths[i]->Deserialise(data);
		data.EndSubSection("InteriorPath");
	}
	return true;
}

AInteriorNetworkNames::NetworkTypes AInteriorNetwork::GetNetworkType() const
{
	return m_eType;
}

AInteriorPath* AInteriorNetwork::GetPath(int index)
{
	return m_apPaths[index];
}

int AInteriorNetwork::FindPathIndex(AInteriorPath* path)
{
	for (int i = 0; i < m_iNumPaths; ++i)
	{
		if (m_apPaths[i] == path)
			return i;
	}
	return -1;
}

void AInteriorNetwork::CreatePathArray(int count)
{
	m_iNumPaths = count;
	m_apPaths = new AInteriorPath*[count]();
}

void AInteriorNetwork::SetNetworkName(const char* name)
{
	m_eType = jpog::FindNetworkType(name);
}
