#include "game/ATarget.h"

#include "game/ADNAManager.h"
#include "game/ADinoInfo.h"
#include "game/ADinoList.h"
#include "game/AGeom.h"
#include "game/AGeomResults.h"
#include "game/AParkManager.h"
#include "game/ASteer.h"
#include "game/ATargetController.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitManager.h"
#include "game/AWallManager.h"
#include "game/Ground.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TSphere.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TTask;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(ATarget, TTask)

const float ATarget::scm_fUnitCompareRadius = 15.0f;

namespace
{

constexpr float MAX_RAY_LENGTH = 200.0f;

bool IsLargeDinosaur(AUnit& dinosaur)
{
	const int index = static_cast<AUnitDinosaur&>(dinosaur).GetDinoIndex();
	return AParkManager::GetDNAManager()->GetDinoList()->GetDinoInfo(index)->GetSizeGroup() == 1;
}

TVector2 ToGround(const TVector3& position)
{
	return TVector2(position.x, position.z);
}

} // namespace

ATarget::ATarget()
    : m_vOrigin(TVector3::VEC_ZERO), m_vDirection(TVector3::VEC_POSX), m_vTerrain(TVector3::VEC_ZERO),
      m_bIsTerrainKnown(false), m_eType(TARGET_POINT), m_pController(nullptr)
{
}

ATarget::~ATarget() = default;

bool ATarget::OnCreate()
{
	return TTask::OnCreate();
}

bool ATarget::OnUpdate(float deltaTime)
{
	if (m_pController)
		m_pController->RequestTargetPosition(*this);
	return TTask::OnUpdate(deltaTime);
}

void ATarget::SetTargetController(const ATargetController& controller)
{
	m_pController = &controller;
}

void ATarget::ClearTargetController()
{
	m_pController = nullptr;
}

int ATarget::GetTargetType()
{
	return m_eType;
}

void ATarget::SetTargetPoint(const TVector3& position)
{
	m_eType = TARGET_POINT;
	m_vOrigin = position;
	if (AParkManager::GetTerrain() && m_vOrigin.x >= 0.0f && m_vOrigin.z >= 0.0f)
		jpog::PutOnGround(m_vOrigin);
	else
		m_vOrigin.y = 0.0f;
	m_vTerrain = m_vOrigin;
	m_bIsTerrainKnown = true;
}

void ATarget::SetTargetUnit(AUnit* unit)
{
	m_eType = TARGET_POINT;
	m_vOrigin = unit->GetSteer().GetPosition();
	m_vTerrain = m_vOrigin;
	m_bIsTerrainKnown = true;
}

void ATarget::SetTargetRay(const TVector3& origin, const TVector3& direction)
{
	m_eType = TARGET_RAY;
	m_vOrigin = origin;
	m_vDirection = direction;
	m_bIsTerrainKnown = false;
}

const TVector3& ATarget::GetTargettedTerrain()
{
	if (m_bIsTerrainKnown)
		return m_vTerrain;
	if (m_eType == TARGET_RAY)
	{
		float distance = jpog::GetDistanceToGround(m_vOrigin, m_vDirection, MAX_RAY_LENGTH);
		if (distance < 0.0f)
			distance = MAX_RAY_LENGTH;
		m_vTerrain = m_vDirection;
		m_vTerrain.Multiply(distance);
		m_vTerrain.Add(m_vOrigin);
		// Quirk `target-park-size`: the original asks for the size only once, so that of the first park counts.
		const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
		static const auto s_fSizeX = static_cast<float>(terrain.GetSizeX());
		static const auto s_fSizeZ = static_cast<float>(terrain.GetSizeZ());
		TMath::Clip(m_vTerrain.x, 0.0f, s_fSizeX);
		TMath::Clip(m_vTerrain.z, 0.0f, s_fSizeZ);
	}
	m_bIsTerrainKnown = true;
	return m_vTerrain;
}

TVector2 ATarget::GetTargettedTerrain2D()
{
	return ToGround(GetTargettedTerrain());
}

// Units

AUnit* ATarget::GetTargettedUnit(AUnit* ignored, const AGeom** geom, TVector3* position)
{
	switch (m_eType)
	{
	case TARGET_POINT:
		return GetUnitForPosition(ignored);
	case TARGET_RAY:
		return GetUnitForRayIntersection(ignored, geom, position);
	default:
		return nullptr;
	}
}

AUnit* ATarget::GetTargettedUnitPrecise(AUnit* ignored, const AGeom** geom, TVector3* position)
{
	return GetTargettedUnit(ignored, geom, position);
}

AUnit* ATarget::GetUnitForPosition(AUnit* ignored)
{
	AUnitManager* manager = AUnitManager::GetUnitManager();
	if (!manager)
		return nullptr;
	const TVector2 place = ToGround(m_vOrigin);
	unsigned int count = 0;
	const AProxUnit* units =
	    manager->VicinityHashCompare(m_vOrigin, scm_fUnitCompareRadius, count, false, 20, false, nullptr);
	AUnit* nearest = nullptr;
	float nearestDistance = std::numeric_limits<float>::max(); // squared
	for (unsigned int i = 0; i < count; ++i)
	{
		AUnit& unit = *units[i].m_pUnit;
		if (&unit == ignored || unit.IsDying() || !unit.IsSelectable())
			continue;
		TVector2 offset = ToGround(unit.GetSteer().GetPosition()) - place;
		if (unit.IsBuilding())
		{
			// From the building's edge, more or less.
			constexpr float PART = 0.4f;
			const TVector2& size = static_cast<AUnitBuilding&>(unit).GetHalfFootPrint();
			offset.x = std::max(std::fabs(offset.x) - size.x * PART, 0.0f);
			offset.y = std::max(std::fabs(offset.y) - size.y * PART, 0.0f);
		}
		const float distance = offset.MagnitudeSq();
		if (distance < nearestDistance)
		{
			nearestDistance = distance;
			nearest = &unit;
		}
	}
	if (nearest)
		nearestDistance /= 5.0f; // rather than a fence

	AWallUnitNode* wall = AParkManager::GetWallManager()->GetClosestWall(m_vOrigin, 15, false, false);
	if (wall && !wall->GetAddonUnit() && (place - ToGround(wall->GetPosition())).MagnitudeSq() < nearestDistance &&
	    wall->GetWallUnit())
		return wall->GetWallUnit();
	return nearest;
}

AUnit* ATarget::GetUnitForRayIntersection(AUnit* ignored, const AGeom** geom, TVector3* position)
{
	AUnitManager* manager = AUnitManager::GetUnitManager();
	if (!manager)
		return nullptr;

	AUnit* nearest = nullptr;
	const AGeom* nearestGeom = nullptr;
	float nearestDistance = MAX_RAY_LENGTH;
	AWallUnitNode* wall = nullptr;
	float wallDistance = 0.0f;
	if (AParkManager::GetWallManager()->FindRayIntersect(m_vOrigin, m_vDirection, MAX_RAY_LENGTH, wall, wallDistance) &&
	    wall && (!geom || wall->GetType() >= WALLTYPE_COUNT_PER_SIZE)) // small fences are easy to look over
	{
		nearestDistance = wallDistance;
		nearest = wall->GetWallUnit();
	}

	// The units around the ray's middle whose spheres it hits. The original sorts them, which changes nothing.
	struct Candidate
	{
		float fDistance;
		AUnit* pUnit;
	};
	std::vector<Candidate> candidates;
	const TVector3 middle = m_vOrigin + m_vDirection * (MAX_RAY_LENGTH / 2.0f);
	unsigned int count = 0;
	const AProxUnit* units =
	    manager->VicinityHashCompare(middle, MAX_RAY_LENGTH / 2.0f, count, false, 500, false, nullptr);
	for (unsigned int i = 0; i < count; ++i)
	{
		AUnit* unit = units[i].m_pUnit;
		if (unit == ignored || unit->IsDying() || !unit->IsA(AVisibleUnit::m_sClass))
			continue;
		const Toshi::TVector4& sphere = static_cast<AVisibleUnit*>(unit)->GetBoundingSphere().AsVector4();
		const float scale = unit->IsDinosaur() && unit->IsUnitDead() ? 0.5f : 1.0f;
		float distance = 0.0f;
		float farDistance = 0.0f;
		if (TMath::RayVsCircle3D(m_vOrigin, m_vDirection, TVector3(sphere.x, sphere.y, sphere.z), scale * sphere.w,
		                         distance, farDistance) > 0 &&
		    distance < nearestDistance)
			candidates.push_back({distance, unit});
	}

	AGeomRayIntersectResult result;
	for (const Candidate& candidate : candidates)
	{
		AUnit& unit = *candidate.pUnit;
		if (!geom && unit.IsDinosaur() && !IsLargeDinosaur(unit))
		{
			if (candidate.fDistance < nearestDistance)
			{
				nearestDistance = candidate.fDistance;
				nearestGeom = nullptr;
				nearest = &unit;
			}
		}
		else if (unit.GetCollisionGeom()->FindRayIntersect(m_vOrigin, m_vDirection, MAX_RAY_LENGTH, result) &&
		         result.GetTime() < nearestDistance)
		{
			nearestDistance = result.GetTime();
			nearestGeom = result.GetGeom();
			nearest = &unit;
		}
	}
	if (geom)
		*geom = nearestGeom;
	if (position)
		*position = m_vOrigin + m_vDirection * nearestDistance;
	return nearest;
}
