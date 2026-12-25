#include "game/AAnimatableObject.h"
#include "game/ABuildingAnimation.h"
#include "game/ABuildingExit.h"
#include "game/ACommonBuildingComponent.h"
#include "game/AInteriorNetwork.h"
#include "game/ALensFlareParticles.h"
#include "game/ALocator.h"
#include "game/AModel.h"
#include "game/AParkEntranceComponent.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/ARoadNetwork.h"
#include "game/ARoadPoint.h"
#include "game/ASafariPoint.h"
#include "game/ASteer.h"
#include "game/ASteerManager.h"
#include "game/AUnitAestheticBoostEffect.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AVisComponent.h"
#include "game/AWeatherManager.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "game/UnitLink.h"
#include "ppropertyparser/PPropertyValue.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "simjpterrain/ATerrainFootprintObstructionData.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TMatrix44.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TModel.h"
#include "toshi/render/TSkeleton.h"
#include "toshi/render/TSkeletonInstance.h"

#include <bit>
#include <cmath>
#include <utility>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TMath;
using Toshi::TMatrix44;
using Toshi::TPCString;
using Toshi::TQuaternion;
using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

// Our names.
constexpr float FLARE_FADE_TIME = 5.0f;
constexpr float TREE_DIRECTIONS = 127.0f; // in half a turn
constexpr int EVENT_CLEAR = 0x95;         // ends the other events of the unit

int GetInteger(const char* name, const PProperties* properties)
{
	int value = 0;
	AUnitFactoryUnitType::GetUnitAttribute(value, name, properties);
	return value;
}

bool IsRainy()
{
	const AWeatherManager::WEATHERTYPE weather = AParkManager::GetWeatherManager()->GetCurrentWeather();
	return weather == AWeatherManager::WEATHER_LIGHT_RAIN || weather == AWeatherManager::WEATHER_HEAVY_RAIN ||
	       weather == AWeatherManager::WEATHER_TORNADO;
}

TVector2 GetFlatPosition(const ARoadPoint& point)
{
	const ARoadPoint::RoadPosition& position = point.GetPosition();
	return TVector2(static_cast<float>(position.m_sX), static_cast<float>(position.m_sZ));
}

} // namespace

AUnitBuilding::AUnitBuilding()
    : m_pExits(nullptr), m_iNumExits(0), m_pNetworks(nullptr), m_iNumNetworks(0), m_apAnimations(nullptr),
      m_iNumAnimations(0), m_vHalfFootPrint(TVector2::VEC_ZERO), m_iUIFootPrintX(0), m_iUIFootPrintY(0),
      m_eBuildingType(BUILDING_NORMAL), m_bAreTreesAdded(false), m_pLensFlares(nullptr), m_uiUnitCountIdentifier(0),
      m_aiHelipadLocators{-1, -1}, m_vRestPoint(TVector2::VEC_ZERO), m_bIsClosed(false), m_bIsOnFence(false),
      m_bIsDeserialising(false), m_fTemptationTime(0.0f), m_pAestheticEffect(nullptr),
      m_vCentreOffset(TVector2::VEC_ZERO), m_uiOverrideFlags(0), m_bAreVisitorsAllowed(false), m_aHelipads(10, 0),
      m_eFacing(FACING_NEGATIVE_Z)
{
	SetAutoSerialiseComponents(false);
}

AUnitBuilding::~AUnitBuilding()
{
	delete[] m_pExits;
	delete[] m_pNetworks;
	for (int i = 0; i < m_iNumAnimations; ++i)
		delete m_apAnimations[i];
	delete[] m_apAnimations;
	delete m_pAestheticEffect;
	m_oParticles.DeleteAll();
	m_oTrees.UnlinkAll(); // DestroyBuildingTrees has deleted them
}

bool AUnitBuilding::OnCreate()
{
	const bool isCreated = AVisibleUnit::OnCreate();
	GetAnimatableObject()->SetAutoMovementBlending(false);
	return isCreated;
}

void AUnitBuilding::OnDestroy()
{
	AParkManager::GetParkEventSystem()->AddUnitEvent(EVENT_CLEAR, m_pProxy);
	RemoveAllUnitsFromBuilding(static_cast<LeaveBuildingReason>(2));
	AUnitBuilding* linked = GetLinkedBuilding();
	if (linked && !linked->IsDying())
		linked->RemoveAllUnitsFromBuilding(static_cast<LeaveBuildingReason>(2));
	if (m_bAreTreesAdded)
	{
		AParkManager::GetTreeManager()->RemoveBuildingTrees(m_oTrees);
		m_bAreTreesAdded = false;
	}
	DeInitialise();
	AVisibleUnit::OnDestroy();
	if (linked && !linked->IsDying())
		AUnitManager::GetUnitManager()->DestroyUnit(linked);
}

void AUnitBuilding::DeInitialise()
{
	PlaceFootPrintUIFlags(false, FACING_POSITIVE_X);
	for (int i = 0; i < m_iNumExits; ++i)
	{
		if (ARoadPoint* point = m_pExits[i].GetRoadPoint())
			point->RemoveBuilding(*this);
		if (ASafariPoint* point = m_pExits[i].GetSafariPoint())
			point->Destroy();
	}
	DestroyBuildingTrees();
	DenitialiseUnitSpecific();
	if (m_pLensFlares)
	{
		jpog::StopLensFlares(m_pLensFlares);
		m_pLensFlares = nullptr;
	}
	m_iNumExits = 0;
}

void AUnitBuilding::InitialiseBuilding(const TVector3& position, FacingDirection facing)
{
	m_eFacing = facing;
	GetAnimatableObject()->GetModelInstance()->m_uiFlags |= AModelInstanceData::FLAG_RENDER;
	GetAnimatableObject()->SetAutoMovementBlending(false);
	TVector3 direction = ConvertFacingToVector(facing);
	direction.RotateY(TMath::PI / 180.0f * -90.0f);
	AUnit::SetFacing(direction);
	AUnit::SetPosition(position);
	ForceAnimationPositionUpdate();

	m_pTypeInfo->GetUnitAttribute(m_iUIFootPrintX, "FootprintX", "Unit");
	m_pTypeInfo->GetUnitAttribute(m_iUIFootPrintY, "FootprintY", "Unit");
	TVector2 flatDirection;
	flatDirection.SetXZFromVector3(GetSteer().GetFacingDir());
	if (std::fabs(TVector2::DotProduct(flatDirection, TVector2::VEC_NEGY)) > 0.5f)
		std::swap(m_iUIFootPrintX, m_iUIFootPrintY);
	const unsigned int halfShift = ASimJPTerrain::s_uiTerrainUIShift - 1;
	m_vHalfFootPrint.x = static_cast<float>(m_iUIFootPrintX << halfShift);
	m_vHalfFootPrint.y = static_cast<float>(m_iUIFootPrintY << halfShift);

	auto* component = static_cast<ACommonBuildingComponent*>(ACommonBuildingComponent::m_sClass.CreateObject());
	component->Initialise(*this, m_pTypeInfo->GetProperties());
	if (!m_bIsDeserialising)
		component->OnPostCreate();
	AddComponent(*component);

	if (const PProperties* properties = m_pTypeInfo->GetSubSection("Building"))
	{
		TVector3 offset;
		if (AUnitFactoryUnitType::GetUnitAttribute(offset, "CentreOffset", properties))
		{
			offset.RotateY(-(static_cast<float>(facing) * TMath::HALF_PI));
			m_vCentreOffset.SetXZFromVector3(offset);
		}
		m_bIsOnFence = GetInteger("NumWallPoints", properties) > 0;
		SetBuildingData(properties);
		CreateBuildingAnimations(properties);
		CreateComponents(properties);
		CreateBuildingExits(properties);
		CreateInteriorNetworks(properties);
		CreateBuildingTrees();
		CreateParticleInfo(properties);
	}
	AttachPaths(facing);
	PlaceFootPrintUIFlags(true, facing);
	UpdateBuildingTemptations();
	InitialiseUnitSpecific();

	m_pAestheticEffect = AUnitAestheticBoostEffect::LoadEffect(this);
	if (m_pAestheticEffect)
	{
		PPropertyValue value;
		value.SetBoolean(true);
		SetAestheticEffectActive(value);
	}
	const int health = GetCommonBuildingComponent()->GetHealth();
	for (ABuildingParticlesNode* node = m_oParticles.Begin(); node != m_oParticles.End(); node = node->Next())
		node->m_oParticles.SetHealth(health);
	InitLensFlares(true);
	UpdateHelipadList(position, direction);
}

void AUnitBuilding::InitialiseUnitSpecific()
{
}

void AUnitBuilding::DenitialiseUnitSpecific()
{
}

void AUnitBuilding::SetBuildingData(const PProperties* properties)
{
	m_eBuildingType = BUILDING_NORMAL;
	TPCString name;
	if (AUnitFactoryUnitType::GetUnitAttribute(name, "BuildingType", properties) &&
	    name.GetCString().CompareNoCase("slave", -1) == 0)
		m_eBuildingType = BUILDING_SLAVE;

	ALocatorSet* locators = GetAnimatableObject()->GetLocatorSet();
	for (int i = 0; i < MAX_HELIPADS; ++i)
	{
		TCString attribute;
		attribute.Format("HelipadLocator%i", i + 1);
		if (!AUnitFactoryUnitType::GetUnitAttribute(name, attribute.GetString(0), properties))
			continue;
		if (const ALocator* locator = locators->GetLocator(name.GetCString()))
			m_aiHelipadLocators[i] = locator->GetID();
	}
}

void AUnitBuilding::CreateComponents(const PProperties* properties)
{
	const int count = GetInteger("NumComponents", properties);
	for (int i = 0; i < count; ++i)
	{
		const PProperties* section = AUnitFactoryUnitType::GetSubSection("Component", i, properties);
		TPCString name;
		if (!section || !AUnitFactoryUnitType::GetUnitAttribute(name, "Type", section))
			continue;
		const TClass* type = TClass::Find(name.GetCString().GetString(0), &AUnitComponent::m_sClass);
		if (!type)
			continue;
		auto* component = static_cast<AUnitComponent*>(type->CreateObject());
		component->Initialise(*this, section);
		if (component->IsA(AVisComponent::m_sClass) || component->IsA(AParkEntranceComponent::m_sClass))
			m_bAreVisitorsAllowed = true;
		AddComponent(*component);
	}
}

void AUnitBuilding::CreateBuildingExits(const PProperties* properties)
{
	m_iNumExits = GetInteger("NumExits", properties);
	if (m_iNumExits <= 0)
		return;
	m_pExits = new ABuildingExit[m_iNumExits];
	for (int i = 0; i < m_iNumExits; ++i)
		m_pExits[i].Create(*this, i, AUnitFactoryUnitType::GetSubSection("Exit", i, properties));
}

void AUnitBuilding::CreateInteriorNetworks(const PProperties* properties)
{
	AUnitFactoryUnitType::GetUnitAttribute(m_iNumNetworks, "NumInteriorNetworks", properties);
	if (m_iNumNetworks <= 0)
		return;
	m_pNetworks = new AInteriorNetwork[m_iNumNetworks];
	for (int i = 0; i < m_iNumNetworks; ++i)
		m_pNetworks[i].Create(*this, i, AUnitFactoryUnitType::GetSubSection("Network", i, properties));
}

void AUnitBuilding::CreateBuildingAnimations(const PProperties* properties)
{
	m_iNumAnimations = GetInteger("NumBuildingAnimations", properties);
	if (m_iNumAnimations <= 0)
		return;
	m_apAnimations = new ABuildingAnimation*[m_iNumAnimations]();
	for (int i = 0; i < m_iNumAnimations; ++i)
	{
		m_apAnimations[i] = ABuildingAnimation::CreateBuildingAnimation(
		    *this, i, AUnitFactoryUnitType::GetSubSection("Anim", i, properties));
	}
}

void AUnitBuilding::CreateBuildingTrees()
{
	AModelInstanceData& model = *GetAnimatableObject()->GetModelInstance();
	Toshi::TSkeletonInstance* instance = model.GetSequence()->GetModelInstance()->GetSkeletonInstance();
	if (!instance)
		return;
	// The same building at the same place always gets the same trees.
	const TVector3 position = GetSteer().GetPosition();
	Toshi::TRandom random;
	random.SetSeed((std::bit_cast<unsigned int>(position.x) << 16) |
	               (std::bit_cast<unsigned int>(position.z) & 0xFFFF));

	Toshi::TSkeleton& skeleton = *instance->GetSkeleton();
	ATreeManager& trees = *AParkManager::GetTreeManager();
	const TCString prefix("t_");
	for (int i = 0; i < skeleton.GetBoneCount(); ++i)
	{
		const char* boneName = skeleton.GetBone(i)->GetResourceName().GetName();
		if (prefix.CompareNoCase(boneName, prefix.Length()) != 0)
			continue;
		// Digits after the name make it unique.
		int end = prefix.Length();
		while (boneName[end] != '\0' && (boneName[end] < '0' || boneName[end] > '9'))
			++end;
		TCString name;
		name.Copy(boneName + prefix.Length(), end - prefix.Length());

		TMatrix44 transform;
		model.GetSequence()->GetTransformObject()->GetLocalMatrix(transform);
		TMatrix44 matrix;
		matrix.Multiply(transform, jpog::GetBaseTransform(*skeleton.GetBone(i)));
		const TVector3 treePosition(matrix(3, 0), matrix(3, 1), matrix(3, 2));
		const ATreeManager::TREEGROUP group = trees.GetTreeGroupEnum(name);
		ATreeManager::ATreeNode* tree =
		    group == ATreeManager::TREEGROUP_NONE
		        ? trees.CreateTreeNodeByTreeName(name, treePosition)
		        : trees.CreateTreeNodeFromGroup(group, static_cast<unsigned int>(random.GetInt()), treePosition);
		if (!tree)
			continue;

		float angle =
		    static_cast<float>(std::atan2(static_cast<double>(matrix(0, 0)), static_cast<double>(matrix(0, 2))));
		TMath::NormaliseAngle(angle);
		tree->m_iDirection = static_cast<signed char>(TMath::RoundToInt(TREE_DIRECTIONS * TMath::ONEOVER_PI * angle));
		tree->m_oRotation.RotateAroundAxis(TVector3::VEC_POSZ,
		                                   TMath::PI / TREE_DIRECTIONS * static_cast<float>(tree->m_iDirection));
		tree->m_vPosition = treePosition;
		m_oTrees.PushFront(tree);
	}
}

void AUnitBuilding::DestroyBuildingTrees()
{
	while (!m_oTrees.IsEmpty())
		delete m_oTrees.Tail();
}

void AUnitBuilding::CreateParticleInfo(const PProperties*)
{
	const PProperties* properties = m_pTypeInfo->GetSubSection("Particles");
	if (!properties)
		return;
	const ACommonBuildingComponent& component = *GetCommonBuildingComponent();
	const int numLocators = GetInteger("NumLocators", properties);
	for (int i = 0; i < numLocators; ++i)
	{
		const PProperties* section = AUnitFactoryUnitType::GetSubSection("Locator", i, properties);
		TPCString name;
		AUnitFactoryUnitType::GetUnitAttribute(name, "Name", section);
		const int numEffects = GetInteger("NumEffects", section);
		ALocator* locator = GetAnimatableObject()->GetLocatorSet()->GetLocator(name.GetCString());
		if (!locator)
			continue;
		for (int j = 0; j < numEffects; ++j)
		{
			auto* node = new ABuildingParticlesNode(*locator);
			ABuildingParticles& particles = node->m_oParticles;
			const PProperties* effect = AUnitFactoryUnitType::GetSubSection("Effect", j, section);
			const auto getHealth = [&component](int percent)
			{ return TMath::CeilToInt(static_cast<float>(component.GetMaxHealth()) * (percent * 0.01f)); };
			int value = 0;
			if (AUnitFactoryUnitType::GetUnitAttribute(value, "DamageStart", effect))
				particles.SetStartHealth(getHealth(value));
			if (AUnitFactoryUnitType::GetUnitAttribute(value, "DamageEnd", effect))
				particles.SetEndHealth(getHealth(value));
			TPCString settings;
			if (AUnitFactoryUnitType::GetUnitAttribute(settings, "Setting", effect))
				particles.SetSettings(settings.GetCString());
			if (AUnitFactoryUnitType::GetUnitAttribute(value, "LinkToAestheticEffect", effect))
				particles.SetLinkedToAestheticEffect();
			particles.Create(component.GetHealth());
			m_oParticles.InsertTail(node);
		}
	}
}

void AUnitBuilding::InitLensFlares(bool isNew)
{
	if (!GetAnimatableObject())
		return;
	const bool isRainy = IsRainy();
	if (!m_pLensFlares)
	{
		m_pLensFlares = jpog::CreateLensFlares();
		if (!m_pLensFlares)
			return;
		m_pLensFlares->SetPosition(GetSteer().GetPosition());
		m_pLensFlares->Attach(GetAnimatableObject()->GetModelInstance()->GetSequence());
		if (isNew)
			m_pLensFlares->FadeIn(FLARE_FADE_TIME);
		else
		{
			m_pLensFlares->Show();
			if (m_pLensFlares->IsHidden() != isRainy)
				m_pLensFlares->SetHidden(isRainy);
		}
	}
	if (isRainy && !m_pLensFlares->IsHidden())
		m_pLensFlares->Hide(FLARE_FADE_TIME);
	else if (!isRainy && m_pLensFlares->IsHidden())
		m_pLensFlares->Unhide(FLARE_FADE_TIME);
}

void AUnitBuilding::UpdateHelipadList(const TVector3&, const TVector3&)
{
	m_aHelipads = Toshi::TArray<jpog::Helipad>(10, 0);
	for (const int id : m_aiHelipadLocators)
	{
		if (id == -1)
			break;
		ALocator* locator = GetAnimatableObject()->GetLocatorSet()->GetLocator(id);
		jpog::Helipad helipad;
		locator->GetTranslate(helipad.m_vPosition);
		locator->GetForwardX(helipad.m_vForward);
		m_aHelipads.Push(helipad);
	}
}

// Roads

void AUnitBuilding::AttachPaths(FacingDirection facing)
{
	ARoadNetwork& network = *AParkManager::GetRoadNetwork();
	for (int i = 0; i < m_iNumExits; ++i)
	{
		ABuildingExit& exit = m_pExits[i];
		if (!exit.IsNormalRoadPoint() || exit.IsFlagSafariRest() || exit.IsSafariRoadPoint())
			continue;
		TVector2 position;
		DetermineRelativeRoadPosition(i, position, facing);
		ARoadPoint* point = network.CreateRoadPoint(position, false);
		if (jpog::IsLoadingGame())
		{
			exit.SetRoadPoint(this, point, false);
			network.ConnectRoadPointToNeighbours(point);
		}
		else
		{
			network.ConnectRoadPointToNeighbours(point);
			exit.SetRoadPoint(this, point, true);
			jpog::LevelGround(GetFlatPosition(*point), 8, 8,
			                  AParkManager::GetParkManager()->GetBuildingFlattenHeight());
		}
		point->BuildDecals();
	}
}

void AUnitBuilding::AttachSafariPaths(FacingDirection facing)
{
	for (int i = 0; i < m_iNumExits; ++i)
	{
		TVector2 position;
		if (m_pExits[i].IsFlagSafariRest())
		{
			DetermineRelativeRoadPosition(i, position, facing);
			m_vRestPoint = position;
		}
		else if (m_pExits[i].IsSafariRoadPoint())
		{
			DetermineRelativeRoadPosition(i, position, facing);
			auto* point = new ASafariPoint;
			point->SetPos(position);
			point->BuildDecals();
			m_pExits[i].SetSafariPoint(this, point);
		}
	}
}

void AUnitBuilding::DetermineRelativeRoadPosition(int exit, TVector2& position, FacingDirection facing)
{
	int width = 0;
	int depth = 0;
	m_pTypeInfo->GetUnitAttribute(width, "FootprintX", "Unit");
	m_pTypeInfo->GetUnitAttribute(depth, "FootprintY", "Unit");
	// From the building's corner to its middle.
	m_pExits[exit].GetRoadPosition(position);
	position.x += 0.5f;
	position.y = 0.5f + position.y;
	position.Add(TVector2(static_cast<float>(width) * -0.5f, static_cast<float>(depth) * -0.5f));
	position.Multiply(static_cast<float>(ASimJPTerrain::s_uiTerrainUIBlockSize));

	const TVector2 relative = position;
	switch (facing)
	{
	case FACING_POSITIVE_X:
		position = TVector2(-relative.y, relative.x);
		break;
	case FACING_POSITIVE_Z:
		position = TVector2(-relative.x, -relative.y);
		break;
	case FACING_NEGATIVE_X:
		position = TVector2(relative.y, -relative.x);
		break;
	default:
		break;
	}
	TVector2 centre;
	centre.SetXZFromVector3(GetSteer().GetPosition());
	position.Add(centre);
	position.Add(m_vCentreOffset);
}

// Footprint

void AUnitBuilding::PlaceFootPrintUIFlags(bool isPlaced, FacingDirection facing)
{
	if (m_vHalfFootPrint.x <= 0.0f || m_vHalfFootPrint.y <= 0.0f)
		return;
	const TVector2 centre = GetFootPrintCentre();
	const unsigned int left = TMath::RoundToInt(centre.x + -m_vHalfFootPrint.x);
	const unsigned int top = TMath::RoundToInt(-m_vHalfFootPrint.y + centre.y);
	const unsigned int right = TMath::RoundToInt(centre.x + m_vHalfFootPrint.x);
	const unsigned int bottom = TMath::RoundToInt(centre.y + m_vHalfFootPrint.y);
	ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	int freeShape = 0;
	if (!isPlaced)
	{
		terrain.ClearRegionLeaveFence(left, top, right, bottom);
		PostBuildingClearRegion(left, top, right, bottom);
	}
	else if (m_pTypeInfo->GetUnitAttribute(freeShape, "FreeBuildingHigh", "Building") && freeShape > 0)
		terrain.PlaceBuildingRegionFreeHigh(left, top, right, bottom, freeShape);
	else if (ATerrainFootprintObstructionData* mask = LoadObstructionMask(facing))
		terrain.PlaceBuildingRegion(left, top, right, bottom, *mask);
	else
		terrain.PlaceBuildingRegion(left, top, right, bottom, false);
	ASteerManager::GetSteerManager()->UpdatePathfinding(left, top, right, bottom, true);
}

void AUnitBuilding::PostBuildingClearRegion(unsigned int, unsigned int, unsigned int, unsigned int)
{
}

ATerrainFootprintObstructionData* AUnitBuilding::LoadObstructionMask(FacingDirection facing)
{
	if (static_cast<unsigned int>(facing) >= FACING_STRAIGHT_COUNT)
		return nullptr;
	if (m_pTypeInfo->HaveCalcTerrainFootprintObstructionData(facing))
		return m_pTypeInfo->GetTerrainFootprintObstructionData(facing);

	const PPropertyValue* value = m_pTypeInfo->GetUnitAttribute("ObstructionMask", "Building");
	const PPropertyValueArray* array = value ? value->GetArray() : nullptr;
	if (!array)
	{
		m_pTypeInfo->SetTerrainFootprintObstructionData(facing, nullptr);
		return nullptr;
	}
	auto* mask = new ATerrainFootprintObstructionData();
	m_pTypeInfo->SetTerrainFootprintObstructionData(facing, mask);

	// The file has the rows from the front to the back, for a building that isn't turned. A block has two cells.
	const int width = m_iUIFootPrintX * 2;
	const int depth = m_iUIFootPrintY * 2;
	const bool isTurned = facing == FACING_POSITIVE_X || facing == FACING_NEGATIVE_X;
	const int numRows = isTurned ? width : depth;
	const int numColumns = isTurned ? depth : width;
	int index = 0;
	for (int row = 0; row < numRows; ++row)
	{
		for (int column = 0; column < numColumns; ++column, ++index)
		{
			if (array->GetValues()[index].GetInteger() == 0)
				continue;
			int x = 0;
			int z = 0;
			switch (facing)
			{
			case FACING_NEGATIVE_Z:
				x = column;
				z = depth - 1 - row;
				break;
			case FACING_POSITIVE_X:
				x = row;
				z = column;
				break;
			case FACING_POSITIVE_Z:
				x = width - 1 - column;
				z = row;
				break;
			default:
				x = width - 1 - row;
				z = depth - 1 - column;
				break;
			}
			mask->m_aucObstructed[x][z] = 1;
		}
	}
	return mask;
}
