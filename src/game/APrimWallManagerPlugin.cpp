#include "game/APrimWallManagerPlugin.h"

#include "game/AParkManager.h"
#include "game/AWallManager.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <limits>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(APrimWallManagerPlugin, APrimPlugin)

namespace
{

const APrimBox g_oSmallWall(TVector3(1.0f, 6.0f, 8.0f));
const APrimBox g_oMediumWall(TVector3(1.5f, 7.0f, 8.0f));
const APrimBox g_oLargeWall(TVector3(3.0f, 11.0f, 8.0f));

// The transform from the box of a section to where the fences are.
ATransform GetWallTransform(const ATransform& transform, const ATransform& rotation, const TVector3& position)
{
	ATransform local(rotation);
	local.SetTranslate(position);
	return ATransform(transform, local);
}

// The sections near a box.
AWallManager::AreaIterator FindWalls(AWallManager& walls, const TVector3& min, const TVector3& max)
{
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const auto toX = [&](float x)
	{ return std::clamp(static_cast<int>(x), 0, static_cast<int>(terrain.GetSizeX()) - 1); };
	const auto toZ = [&](float z)
	{ return std::clamp(static_cast<int>(z), 0, static_cast<int>(terrain.GetSizeZ()) - 1); };
	return walls.AreaIteratorBegin(toX(min.x), toZ(min.z), toX(max.x), toZ(max.z));
}

} // namespace

const APrim* APrimWallManagerPlugin::sm_cvWallPrim[3] = {&g_oSmallWall, &g_oMediumWall, &g_oLargeWall};
const TVector3 APrimWallManagerPlugin::sm_cvWallOffset[3] = {TVector3(0.0f, -3.0f, 0.0f), TVector3(0.0f, -3.5f, 0.0f),
                                                             TVector3(0.0f, -5.5f, 0.0f)};

APrimWallManagerPlugin::APrimWallManagerPlugin() : m_pManager(nullptr)
{
}

APrimWallManagerPlugin::APrimWallManagerPlugin(AWallManager* walls) : m_pManager(walls)
{
	for (int i = 0; i < WALLDIR_COUNT; ++i)
	{
		Toshi::TMatrix44 rotation(Toshi::TMatrix44::IDENTITY);
		rotation.RotateY(AWallManager::GetModelYRot(static_cast<eWallDirEnum>(i)) - TMath::PI);
		m_aRotations[static_cast<std::size_t>(i)] = ATransform(rotation);
	}
}

APrimWallManagerPlugin::APrimWallManagerPlugin(const APrimWallManagerPlugin& other) = default;

APrimWallManagerPlugin::~APrimWallManagerPlugin() = default;

void APrimWallManagerPlugin::GetBoundingSphere(Toshi::TSphere& sphere) const
{
	sphere.Set(0.0f, 0.0f, 0.0f, 0.0f);
}

bool APrimWallManagerPlugin::FindIntersect(const ATransform* transform, const APrim* other,
                                           const ATransform* otherTransform, APrimIntersectResult* result) const
{
	Toshi::TSphere sphere;
	other->GetBoundingSphere(sphere);
	const Toshi::TVector4& data = sphere.AsVector4();
	const float radius = data.w;
	TVector3 centre;
	ATransform::TransformVector(centre, *otherTransform, TVector3(data.x, data.y, data.z));

	bool isHit = false;
	for (AWallManager::AreaIterator it = FindWalls(*m_pManager, TVector3(-radius, -radius, -radius) + centre,
	                                               TVector3(radius, radius, radius) + centre);
	     it != m_pManager->AreaIteratorEnd(); ++it)
	{
		AWallUnitNode& wall = *it;
		const int size = GetWallSize(wall.GetType());
		const ATransform world = GetWallTransform(*transform, m_aRotations[static_cast<std::size_t>(wall.GetDir())],
		                                          sm_cvWallOffset[size] + wall.GetPosition());
		if (Imp_FindPrimIntersect(sm_cvWallPrim[size], &world, other, otherTransform, result))
			isHit = true;
	}
	return isHit;
}

float APrimWallManagerPlugin::FindRayIntersect(const ATransform* transform, const TVector3& origin,
                                               const TVector3& direction, RayIntersectList& list, float maxDistance,
                                               int maxCount) const
{
	AWallUnitNode* wall;
	return FindRayIntersect_WallNode(transform, origin, direction, list, maxDistance, maxCount, wall);
}

float APrimWallManagerPlugin::FindRayIntersect_WallNode(const ATransform* transform, const TVector3& origin,
                                                        const TVector3& direction, RayIntersectList& list,
                                                        float maxDistance, int maxCount, AWallUnitNode*& wall) const
{
	constexpr float FAR_AWAY = std::numeric_limits<float>::max();
	TVector3 min(FAR_AWAY, FAR_AWAY, FAR_AWAY);
	TVector3 max(-FAR_AWAY, -FAR_AWAY, -FAR_AWAY);
	AddPoint(origin, min, max);
	AddPoint(direction * maxDistance + origin, min, max);

	wall = nullptr;
	float closest = FAR_AWAY;
	for (AWallManager::AreaIterator it = FindWalls(*m_pManager, min, max); it != m_pManager->AreaIteratorEnd(); ++it)
	{
		AWallUnitNode& candidate = *it;
		const int size = GetWallSize(candidate.GetType());
		const ATransform world =
		    GetWallTransform(*transform, m_aRotations[static_cast<std::size_t>(candidate.GetDir())],
		                     sm_cvWallOffset[size] + candidate.GetPosition());
		const float distance =
		    Imp_FindPrimRayIntersect(sm_cvWallPrim[size], &world, origin, direction, list, maxDistance, maxCount);
		if (distance >= 0.0f && distance < closest)
		{
			closest = distance;
			wall = &candidate;
		}
	}
	return wall ? closest : -1.0f;
}

int APrimWallManagerPlugin::GetWallSize(int type) const
{
	if (type >= WALLTYPE_GATE && type < WALLTYPE_COUNT)
		return (type - WALLTYPE_GATE) % 3;
	return type >= 0 && type < WALLTYPE_GATE ? type / WALLTYPE_COUNT_PER_SIZE : 0;
}

void APrimWallManagerPlugin::AddPoint(const TVector3& point, TVector3& min, TVector3& max) const
{
	min.Set(std::min(min.x, point.x), std::min(min.y, point.y), std::min(min.z, point.z));
	max.Set(std::max(max.x, point.x), std::max(max.y, point.y), std::max(max.z, point.z));
}
