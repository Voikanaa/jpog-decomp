#include "game/ARoadAddonPlacementState.h"

#include "game/AAnimationSystem.h"
#include "game/AModelRepos.h"
#include "game/AParkManager.h"
#include "game/APlayerInfo.h"
#include "game/ARoadNetwork.h"
#include "game/ARoadPoint.h"
#include "game/ASoundManager.h"
#include "game/AUnitFactory.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/Ground.h"
#include "game/UnitLink.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TSceneObject.h"

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_NO_STATICS(ARoadAddonPlacementState)
JPOG_DEFINE_CLASS_COMMON(ARoadAddonPlacementState, ABuildPlacementState)

namespace
{

constexpr int SOUND_PAID = 0xC;

enum Text : int
{
	TEXT_NOT_A_ROAD = 0x1465,
	TEXT_ALREADY_THERE = 0x1469,
	TEXT_REPLACES = 0x146A // something else that the player has built
};

AModelRepos& GetModels()
{
	return *jpog::GetAnimationSystem()->GetModelRepos();
}

// The middle of a cell.
int GetCellCentre(int cell)
{
	return (cell << ASimJPTerrain::s_uiTerrainUIShift) + static_cast<int>(ASimJPTerrain::s_uiTerrainUIBlockSize >> 1);
}

} // namespace

// It needs a type.
TObject* TSTDCALL ARoadAddonPlacementState::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL ARoadAddonPlacementState::CreateObjectInPlace(void*)
{
	return nullptr;
}

ARoadAddonPlacementState::ARoadAddonPlacementState(const char* unitType)
    : ABuildPlacementState(unitType),
      m_iAddonType(ARoadNetwork::GetRoadNetwork()->GetRoadAddonTypeIndexForModel(Toshi::TCString(unitType)))
{
}

ARoadAddonPlacementState::~ARoadAddonPlacementState() = default;

void ARoadAddonPlacementState::OnRemoval()
{
	if (m_pModel)
	{
		SetModelVisible(false, false);
		GetModels().DeInstantiateModel(m_pModel, true);
		m_pModel = nullptr;
	}
	ABuildPlacementState::OnRemoval();
}

AUnitBuilding* ARoadAddonPlacementState::PlaceThing(bool& isDone)
{
	isDone = true;
	ARoadPoint* point =
	    ARoadNetwork::GetRoadNetwork()->GetRoadPoint(GetCellCentre(m_pInfo->m_iLeft), GetCellCentre(m_pInfo->m_iTop));
	if (!point || point->GetAddonIndex() == m_iAddonType)
		return nullptr;
	m_pModel->GetInstance()->GetTransformObject()->SetParent(jpog::GetSceneLights(jpog::LIGHTS_MODELS));
	APlayerInfo* player = AParkManager::GetPlayerInfo();
	player->HaveCost(m_pInfo->m_iCost, APlayerInfo::MONEY_BUILDING);
	TVector3 position = point->GetPosition3D();
	jpog::PutOnGround(position);
	position.y += -3.0f;
	player->AddMoneyChange(position, -m_pInfo->m_iCost, false);
	ASoundManager::GetInstance()->PlaySound(SOUND_PAID);
	point->SetAddonPiece(m_iAddonType, m_pModel); // which has the model now
	m_pModel = nullptr;
	LoadModel();
	return nullptr;
}

void ARoadAddonPlacementState::CalculateBlockFlags()
{
	Toshi::TLocale& locale = *Toshi::TSystem::GetLocale();
	const int x = GetCellCentre(m_pInfo->m_iLeft);
	const int z = GetCellCentre(m_pInfo->m_iTop);
	if (!AParkManager::GetTerrain()->IsRoad(x, z))
	{
		SetModelVisible(false, false);
		m_pInfo->m_uiBlockFlags = BLOCKFLAGS_ALL_BLOCKED;
		m_oMessage = locale.Get(TEXT_NOT_A_ROAD);
		return;
	}
	m_oMessage = Toshi::TLString();
	m_pInfo->m_uiBlockFlags = 0;
	if (!m_pModel)
		return;

	ARoadNetwork* network = ARoadNetwork::GetRoadNetwork();
	ARoadPoint* point = network->GetRoadPoint(x, z);
	ARoadAddonType::PositionStyle style = network->GetRoadAddonType(m_iAddonType)->GetPositionStyle();
	int offset[2];
	TVector3 direction;
	point->DetermineAddonPosition(offset, direction, style);
	TVector3 position(static_cast<float>(x + offset[0]), 0.0f, static_cast<float>(z + offset[1]));
	jpog::PutOnGround(position);
	SetModelVisible(true, false);
	Toshi::TTransformObject& transform = *m_pModel->GetInstance()->GetTransformObject();
	transform.SetTranslate(position);
	const float angle = TMath::ATan2(direction.x, direction.z);
	transform.SetEuler(TVector3(TMath::HALF_PI, angle + TMath::PI, 0.0f));

	const int present = point->GetAddonIndex();
	if (present == -1)
		return;
	if (present == m_iAddonType)
		m_oMessage = locale.Get(TEXT_ALREADY_THERE);
	else if (point->GetAddonType()->GetAutoWeight() == 0)
		m_oMessage = locale.Get(TEXT_REPLACES);
}

bool ARoadAddonPlacementState::LoadTraits()
{
	if (m_iAddonType == -1 || m_pInfo->m_sUnitType.IsEmpty())
		return false;
	AUnitFactoryUnitType* type = AUnitManager::GetUnitManager()->GetUnitFactory()->GetUnitType(
	    Toshi::TSystem::GetCStringPool()->Get(m_pInfo->m_sUnitType));
	m_pInfo->m_iFootPrintX = 1;
	m_pInfo->m_iFootPrintY = 1;
	m_pInfo->m_iRoadAttachment = 1;
	m_pInfo->m_iNumPoints = 1;
	m_pInfo->m_pPoints = new PlacementPoint[1]{{0, 0, POINT_ROAD}};
	m_pInfo->m_oScreenName = type->GetScreenName();
	m_pInfo->m_iCost = 0;
	type->GetUnitAttribute(m_pInfo->m_iCost, "BuildCost", "Traits");
	if (!type->GetUnitAttribute(m_sModel, "Model", "Animations"))
		return false;
	LoadModel();
	return true;
}

bool ARoadAddonPlacementState::CanRotateThing()
{
	return false;
}

void ARoadAddonPlacementState::RotateThing(int)
{
}

void ARoadAddonPlacementState::LoadModel()
{
	AModelRepos& models = GetModels();
	m_pModel = models.InstantiateModel(ARoadNetwork::GetRoadNetwork()->GetRoadAddonType(m_iAddonType)->GetModelFile(),
	                                   jpog::GetSceneLights(jpog::LIGHTS_PREVIEW));
	m_pModel = models.InstantiateVisibleModel(m_pModel);
	SetModelVisible(false, true);
}

void ARoadAddonPlacementState::SetModelVisible(bool isVisible, bool isForced)
{
	if (isVisible == m_bIsModelVisible && !isForced)
		return;
	m_bIsModelVisible = isVisible;
	if (!m_pModel)
		return;
	if (isVisible)
	{
		m_pModel = GetModels().InstantiateVisibleModel(m_pModel);
		m_pModel->GetInstance()->SetVisible(true);
	}
	else
	{
		m_pModel->GetInstance()->SetVisible(false);
		m_pModel = GetModels().RemoveInvisibleModel(m_pModel);
	}
}
