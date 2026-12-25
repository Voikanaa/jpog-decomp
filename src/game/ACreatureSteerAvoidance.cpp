// How dinosaurs and people keep away from obstacles, trees and each other.

#include "game/ACreatureSteer.h"
#include "game/AParkManager.h"
#include "game/ASteerLines.h"
#include "game/ASteerTraits.h"
#include "game/ATreeManager.h"
#include "game/AUnitManager.h"
#include "game/Ground.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/terrain/THeightField.h"

#include <algorithm>
#include <cmath>

using Toshi::THeightField;
using Toshi::TMath;
using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

// The shapes of units: their ASteerType.
constexpr int SHAPE_CIRCLE = 0;
constexpr int SHAPE_LONG = 1;

bool TSTDCALL IsNoBuilding(AUnit* unit)
{
	return !unit->IsBuilding();
}

float ATan2(float y, float x)
{
	return static_cast<float>(std::atan2(static_cast<double>(y), static_cast<double>(x)));
}

} // namespace

void ACreatureSteer::ObjectObstructedPush(unsigned char& obstructFlags, unsigned char otherFlags, TVector2& push)
{
	// Our names. Only two of the four sides are written.
	constexpr unsigned char BLOCKED_LEFT = 0x22;
	constexpr unsigned char BLOCKED_TOP = 0x88;
	constexpr unsigned char PUSHED_LEFT = 0x20;
	constexpr unsigned char PUSHED_TOP = 0x80;
	if (push.x < 0.0f && (otherFlags & BLOCKED_LEFT) != 0)
	{
		obstructFlags |= PUSHED_LEFT;
		push.x = 0.0f;
	}
	if (push.y < 0.0f && (otherFlags & BLOCKED_TOP) != 0)
	{
		obstructFlags |= PUSHED_TOP;
		push.y = 0.0f;
	}
}

void ACreatureSteer::HardAvoidWorld(ASteerManager& manager, float)
{
	if (m_eVehicleType == SHAPE_CIRCLE || m_eVehicleType == SHAPE_LONG)
		HardAvoidWorldAsSphere(manager, GetRadius());
}

void ACreatureSteer::HardAvoidWorldAsSphere(ASteerManager& manager, float radius)
{
	// The cells around the last movement.
	const float scale = manager.GetOOLandScale();
	const auto getFirst = [&](float a, float b)
	{
		const int first = std::min(TMath::FloorToInt((a + -radius) * scale), TMath::FloorToInt((b + -radius) * scale));
		return std::max(first, 0);
	};
	const auto getLast = [&](float a, float b, unsigned int size)
	{
		const int last = std::max(TMath::CeilToInt((a + radius) * scale), TMath::CeilToInt((b + radius) * scale));
		return std::min(last, static_cast<int>(size) - 1);
	};
	ASteerLine lines[jpog::MAX_STEER_LINES];
	int numLines = 0;
	int numHorizontal = 0;
	int numVertical = 0;
	manager.ComputeLineDatabase(
	    lines, m_uiLevel, getFirst(m_oPosition.x, m_oLastPosition.x), getFirst(m_oPosition.z, m_oLastPosition.z),
	    getLast(m_oPosition.x, m_oLastPosition.x, manager.GetLandSizeX()),
	    getLast(m_oPosition.z, m_oLastPosition.z, manager.GetLandSizeZ()), numLines, numHorizontal, numVertical);
	if (numLines <= 0)
		return;
	constexpr int MAX_STEPS = 2;
	TVector2 from(m_oLastPosition.x, m_oLastPosition.z);
	TVector2 to(m_oPosition.x, m_oPosition.z);
	jpog::MoveAlongLines(from, to, lines, numLines, numHorizontal, radius, MAX_STEPS);
	m_oPosition.x = from.x;
	m_oPosition.z = from.y;
}

void ACreatureSteer::HardAvoidObject(ASteerManager&, ASteer& other, float)
{
	if (!other.IsAvoidanceSteer())
		return;
	const int otherType = other.GetVehicleType();
	const ASteerTraits& otherTraits = other.GetTraits();
	if (m_eVehicleType == SHAPE_CIRCLE)
	{
		if (otherType == SHAPE_CIRCLE)
			HardAvoidSphereSphere(m_pTraits->m_fRadius, other, otherTraits.m_fRadius);
		else if (otherType == SHAPE_LONG)
			HardAvoidSphereCapsule(m_pTraits->m_fRadius, other, otherTraits.m_fRadius, otherTraits.m_fHalfRadius);
	}
	else if (m_eVehicleType == SHAPE_LONG && otherType == SHAPE_LONG)
	{
		HardAvoidSphereSphere(GetRadius(), other, otherTraits.m_fRadius + otherTraits.m_fHalfRadius);
	}
}

void ACreatureSteer::HardAvoidSphereSphere(float radius, ASteer& other, float otherRadius)
{
	const TVector3 otherPosition = other.GetPosition();
	const TVector3 position = GetPosition();
	const TVector2 distance(-otherPosition.x + position.x, -otherPosition.z + position.z);
	const float distanceSq = TVector2::DotProduct(distance, distance);
	const float reach = radius + otherRadius;
	if (distanceSq >= reach * reach || distanceSq == 0.0f)
		return;

	// The heavier one moves less.
	const float mass = other.GetTraits().m_fMass + m_pTraits->m_fMass;
	const float share = mass > 0.0f ? -(m_pTraits->m_fMass / mass) + 1.0f : 0.5f;
	TVector2 push = distance * ((reach / std::sqrt(distanceSq) + -1.0f) * share);
	ObjectObstructedPush(m_uiObstructFlags, other.GetObstructFlags(), push);
	m_oPosition.Set(position.x + push.x, position.y, position.z + push.y);
}

void ACreatureSteer::HardAvoidSphereCapsule(float radius, ASteer& other, float otherRadius, float halfLength)
{
	const TVector3 facing3D = other.GetFacingDir();
	const TVector2 facing(facing3D.x, facing3D.z);
	const TVector3 otherPosition = other.GetPosition();
	const TVector3 position = GetPosition();
	TVector2 distance(-otherPosition.x + position.x, -otherPosition.z + position.z);
	const float side = distance.y * facing.x + distance.x * -facing.y;
	const float reach = radius + otherRadius;
	if (reach <= std::fabs(side))
		return;
	const float along = distance.y * facing.y + distance.x * facing.x;
	if (std::fabs(along) >= otherRadius + halfLength + radius)
		return;

	TVector2 push;
	if (halfLength > std::fabs(along))
	{
		// To the side.
		float amount = -std::fabs(side) + reach;
		if (side < 0.0f)
			amount = -amount;
		push.Set(-facing.y * amount, amount * facing.x);
	}
	else
	{
		// Away from the closer end.
		if (along < 0.0f)
			distance += facing * halfLength;
		else
			distance -= facing * halfLength;
		const float distanceSq = TVector2::DotProduct(distance, distance);
		if (distanceSq >= reach * reach)
			return;
		push = distance * (-(std::sqrt(distanceSq) / reach) + 1.0f);
	}
	ObjectObstructedPush(m_uiObstructFlags, other.GetObstructFlags(), push);
	m_oPosition.Set(position.x + push.x, position.y, position.z + push.y);
}

void ACreatureSteer::DynamicObjectCollision(float time, unsigned int max)
{
	if (!IsFlags(FLAG_NO_AVOIDANCE_STEER))
	{
		unsigned int count = 0;
		const AProxUnit* units =
		    AUnitManager::GetUnitManager()->UnitHashCompare(GetParentUnit(), count, false, max, &IsNoBuilding);
		for (unsigned int i = 0; i < count; ++i)
			HardAvoidObject(*ASteerManager::GetSteerManager(), units[i].m_pUnit->GetSteer(), time);
	}
	if (!IsFlags(FLAG_NOT_ON_GROUND))
		jpog::PutOnGround(m_oPosition);
}

void ACreatureSteer::AvoidOtherObject(ASteerManager*, ASteer* other, float time, ACreatureSteerInfluence& influence)
{
	constexpr float MIN_DISTANCE_SQ = 0.01f;
	const float radius = GetRadius();
	const float reach = radius + other->GetCollisionRadius();
	influence.m_pSteer = nullptr;
	influence.m_fTurn = 0.0f;
	influence.m_fWeight = 0.0f;

	// Where it will be, if the other one doesn't move.
	const TVector3 otherPosition = other->GetPosition();
	TVector2 movement = m_oFacing * m_fSpeed * time;
	const TVector2 position = TVector2(m_oPosition.x, m_oPosition.z) + movement;
	const TVector2 distance = position - TVector2(otherPosition.x, otherPosition.z);
	const float distanceSq = TVector2::DotProduct(distance, distance);
	if (distanceSq >= reach * reach || distanceSq <= MIN_DISTANCE_SQ)
		return;
	movement += distance * ((reach / std::sqrt(distanceSq) + -1.0f) * 0.5f);
	// As in the original: only if almost nothing of the movement is left.
	if (movement.MagnitudeSq() >= MIN_DISTANCE_SQ)
		return;
	movement.Normalise();
	const float cross = -TVector2::CrossProduct(m_oFacing, movement);
	const float turn = ATan2(cross, TVector2::DotProduct(movement, m_oFacing));
	influence.m_fTurn = turn / TMath::PI;
	influence.m_fWeight = 1.0f + -((cross + 1.0f) * (cross + 1.0f));
	influence.m_pSteer = other;
}

// Not used in the original.
void ACreatureSteer::SoftAvoidAsSphere(ASteerManager& manager, float, float time, float& turn, float& weight)
{
	constexpr unsigned int MAX_INFLUENCES = 10;
	ACreatureSteerInfluence influences[MAX_INFLUENCES];
	const unsigned int count = manager.AvoidOtherObjects(time, this, MAX_INFLUENCES, influences);
	float sum = 0.0f;
	for (unsigned int i = 0; i < count; ++i)
		sum = sum + influences[i].m_fWeight;
	if (sum <= 0.0f)
	{
		weight = 0.0f;
		return;
	}
	const float scale = 1.0f / sum;
	for (unsigned int i = 0; i < count; ++i)
	{
		ACreatureSteerInfluence& influence = influences[i];
		influence.m_fShare = influence.m_fWeight * scale;
		turn = influence.m_fShare * influence.m_fTurn + turn;
		weight = std::max(weight, influence.m_fWeight);
	}
}

// Away from land around the unit that isn't good. Not used in the original.
void ACreatureSteer::ComputeFieldImpulses(float& turn, float& weight, float defaultTurn)
{
	constexpr float DIAGONAL = 0.707106769f;
	constexpr float DIRECTIONS[8][2] = {{0.0f, -1.0f}, {-DIAGONAL, -DIAGONAL}, {-1.0f, 0.0f}, {-DIAGONAL, DIAGONAL},
	                                    {0.0f, 1.0f},  {DIAGONAL, DIAGONAL},   {1.0f, 0.0f},  {DIAGONAL, -DIAGONAL}};
	constexpr float MIN_IMPULSE = 0.05f;
	const float radius = GetRadius();
	const TVector2 position(m_oPosition.x, m_oPosition.z);
	ASteerManager& manager = *ASteerManager::GetSteerManager();
	TVector2 impulse(0.0f, 0.0f);
	for (const auto& [x, z] : DIRECTIONS)
	{
		const TVector2 direction(x, z);
		const TVector2 place = position + direction * -radius;
		impulse += direction * (manager.GetPassability(place.x, place.y, m_uiLevel) * (1.0f / 255.0f));
	}
	const float impulseSq = TVector2::DotProduct(impulse, impulse);
	if (impulseSq <= MIN_IMPULSE)
	{
		turn = defaultTurn;
		weight = MIN_IMPULSE;
		return;
	}
	const float strength = std::sqrt(impulseSq);
	impulse.Multiply(1.0f / strength);
	turn = ATan2(impulse.x * m_oFacing.y + -(impulse.y * m_oFacing.x), TVector2::DotProduct(impulse, m_oFacing)) /
	       TMath::PI;
	weight = std::min(0.5f * strength, 1.0f);
}

// Past the trees in front of it. The last trees count the most.
void ACreatureSteer::ComputeTreeImpulses(float& turn, float& weight, float)
{
	constexpr float MARGIN = 0.5f;
	turn = 0.0f;
	weight = 0.0f;
	const float radius = GetRadius();
	const float range = (GetEffectiveSpeed() + 1.0f) * radius;
	const THeightField& field = *AParkManager::GetTerrain()->GetHeightField();
	const int left = std::max(TMath::FloorToInt(-range + m_oPosition.x), 0);
	const int top = std::max(TMath::FloorToInt(m_oPosition.z + -range), 0);
	const int right = std::min(TMath::CeilToInt(m_oPosition.x + range), static_cast<int>(field.GetFieldSizeX()) - 1);
	const int bottom = std::min(TMath::CeilToInt(m_oPosition.z + range), static_cast<int>(field.GetFieldSizeZ()) - 1);

	const float rangeSq = range * range + (range + range) * MARGIN * MARGIN + MARGIN * MARGIN;
	float space = 0.0f; // to the side of a tree
	if (m_eVehicleType == SHAPE_CIRCLE)
		space = MARGIN + radius;
	else if (m_eVehicleType == SHAPE_LONG)
		space = MARGIN + m_pTraits->m_fRadius;

	ATreeManager& trees = *AParkManager::GetTreeManager();
	TVector3 tree;
	for (bool isTree = trees.GetType1PointInRegion(left, top, right, bottom, tree); isTree;
	     isTree = trees.GetNextType1PointInRegion(tree))
	{
		const TVector2 way(-m_oPosition.x + tree.x, -m_oPosition.z + tree.z);
		if (TVector2::DotProduct(way, m_oFacing) <= 0.0f)
			continue;
		const float distanceSq = way.MagnitudeSq();
		if (distanceSq >= rangeSq)
			continue;
		const float side = TVector2::CrossProduct(way, m_oFacing);
		TVector2 past(m_oFacing.y * space, space * -m_oFacing.x);
		if (side > 0.0f)
			past.Multiply(-1.0f);
		past.Add(way);
		past.Normalise();
		const float pastSide = TVector2::CrossProduct(past, m_oFacing);
		if (pastSide * side > 0.0f)
			continue; // it goes past anyway
		const float treeTurn = ATan2(pastSide, TVector2::DotProduct(past, m_oFacing)) / TMath::PI;
		const float treeWeight = -(distanceSq / rangeSq) + 1.0f;
		turn = (1.0f + -treeWeight) * turn + treeTurn * treeWeight;
		weight = std::max(weight, treeWeight);
	}
}
