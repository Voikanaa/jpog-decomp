#include "game/AUnitRoadBuilding.h"

#include "game/ABuildingExit.h"
#include "game/AKinematicsObstruction.h"
#include "game/AParkManager.h"
#include "game/ARoadPoint.h"
#include "game/ASteer.h"
#include "game/AUnitFactoryUnitType.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS_WITH_VERSION(AUnitRoadBuilding, AUnitBuilding, 0x10000)

namespace
{

// The way the building stands; its model is turned.
TVector3 GetBuildingFacing(AUnit& building)
{
	TVector3 facing = building.GetSteer().GetFacingDir();
	facing.RotateY(TMath::PI / 180.0f * 90.0f);
	return facing;
}

} // namespace

AUnitRoadBuilding::AUnitRoadBuilding()
    : m_pObstructions(nullptr), m_fAestheticBoost(0.0f), m_uiUnused(0), m_bUnused(true)
{
}

AUnitRoadBuilding::~AUnitRoadBuilding()
{
	delete m_pObstructions;
}

bool AUnitRoadBuilding::Serialise(ASaveData& data)
{
	const bool isSaved = AUnitBuilding::Serialise(data);
	PlaceFootPrintUIFlags(true, ConvertVectorToFacing(GetBuildingFacing(*this)));
	return isSaved;
}

bool AUnitRoadBuilding::Deserialise(ASaveData& data)
{
	const bool isLoaded = AUnitBuilding::Deserialise(data);
	PlaceFootPrintUIFlags(true, ConvertVectorToFacing(GetBuildingFacing(*this)));
	return isLoaded;
}

AKinematicsObstructionArray* AUnitRoadBuilding::GetKinematicsObstructionArray()
{
	return m_pObstructions;
}

void AUnitRoadBuilding::InitialiseUnitSpecific()
{
	Toshi::TCStringPool* pool = Toshi::TSystem::GetCStringPool();
	m_pTypeInfo->GetUnitAttribute(m_fAestheticBoost, pool->Get("AestheticBoost"), pool->Get("Building"));
	TVector3 position = TVector3::VEC_ZERO;
	for (int i = 0; i < GetMaxBuildings(); ++i)
	{
		ARoadPoint* point = GetBuildingExitForIndex(i)->GetRoadPoint();
		if (point && point->IsIntersection())
		{
			position = point->GetPosition3D();
			point->ClearAddonPiece();
			point->SetAttachmentBuilding(true);
			break;
		}
	}
	const PProperties* properties = m_pTypeInfo->GetSubSection("Obstructions");
	if (!properties)
		return;
	m_pObstructions = new AKinematicsObstructionArray;
	if (!m_pObstructions->Initialise(position, TVector3::VEC_POSX, properties) || m_pObstructions->Size() == 0)
	{
		delete m_pObstructions;
		m_pObstructions = nullptr;
	}
}

void AUnitRoadBuilding::DenitialiseUnitSpecific()
{
}

void AUnitRoadBuilding::PostBuildingClearRegion(unsigned int, unsigned int, unsigned int, unsigned int)
{
	for (int i = 0; i < GetMaxBuildings(); ++i)
	{
		if (ARoadPoint* point = GetBuildingExitForIndex(i)->GetRoadPoint())
		{
			const ARoadPoint::RoadPosition& position = point->GetPosition();
			AParkManager::GetTerrain()->SetUIFlags(position.m_sX, position.m_sZ, ASimJPTerrain::s_uiRoad);
			point->SetAttachmentBuilding(false);
		}
	}
}

void AUnitRoadBuilding::PlaceFootPrintUIFlags(bool isPlaced, FacingDirection facing)
{
	AUnitBuilding::PlaceFootPrintUIFlags(isPlaced, facing);
}
