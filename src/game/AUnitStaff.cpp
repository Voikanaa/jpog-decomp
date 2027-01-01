#include "game/AUnitStaff.h"

#include "game/AActualStaffController.h"
#include "game/AParkManager.h"
#include "game/AParkStatistics.h"
#include "game/AUnitManager.h"
#include "game/ParkState.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/render/DefineClass.h"
#include "toshi/terrain/THeightField.h"

#include <algorithm>
#include <cmath>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector2;
using Toshi::TVector3;

namespace
{

// The last place on the map.
TVector2 GetMapSize()
{
	const Toshi::THeightField& field = *AParkManager::GetTerrain()->GetHeightField();
	return TVector2(static_cast<float>(field.GetFieldSizeX() - 1), static_cast<float>(field.GetFieldSizeZ() - 1));
}

} // namespace

JPOG_DEFINE_ABSTRACT_CLASS(AUnitStaff, AVisibleUnit)

AUnitStaff::AUnitStaff()
{
	AParkManager::GetParkStats()->AccumulateStatistic(AParkStatistics::STATISTIC_STAFF_POPULATION, 1.0f);
}

AUnitStaff::~AUnitStaff()
{
	AParkManager::GetParkStats()->AccumulateStatistic(AParkStatistics::STATISTIC_STAFF_POPULATION, -1.0f);
	AUnit* depot = AUnitStaff::GetDepot();
	if (!depot || depot->IsDying())
		return;
	if (AUnitComponent* controller = static_cast<AVisibleUnit*>(depot)->GetComponent(AActualStaffController::m_sClass))
		static_cast<AActualStaffController*>(controller)->StaffDestroyed(this);
}

AUnitOrders* AUnitStaff::StaticGetOrders()
{
	return AUnit::StaticGetOrders();
}

bool AUnitStaff::IsSerialiseable()
{
	return true;
}

bool AUnitStaff::Serialise(ASaveData& data)
{
	AVisibleUnit::Serialise(data);
	AUnitManager::GetUnitManager()->SerialiseUnitProxy(data, m_pDepot);
	return true;
}

bool AUnitStaff::Deserialise(ASaveData& data)
{
	AVisibleUnit::Deserialise(data);
	AUnitManager::GetUnitManager()->DeserialiseUnitProxy(data, m_pDepot);
	return true;
}

void AUnitStaff::OnDestroy()
{
	AVisibleUnit::OnDestroy();
}

void AUnitStaff::GetSceneGraphType(bool& hasShadow, int& kind)
{
	hasShadow = false;
	kind = 0;
}

// The depot

void AUnitStaff::SetDepot(AUnit* depot)
{
	if (depot)
		m_pDepot = jpog::GetUnitProxy(*depot);
	else
		m_pDepot = nullptr;
}

AUnit* AUnitStaff::GetDepot()
{
	return AUnit::GetUnitFromProxy(m_pDepot);
}

void AUnitStaff::JumpToDepot()
{
	if (AUnit* depot = AUnit::GetUnitFromProxy(m_pDepot))
		depot->TransferControlJumpToUnit();
}

void AUnitStaff::FireStaff()
{
	StaffFiredByDepot();
}

void AUnitStaff::StaffFiredByDepot()
{
	UnitExitPark();
}

// What some staff can do

void AUnitStaff::CmdIncomingVisitors()
{
}

void AUnitStaff::CmdGoTo(const TVector3&)
{
}

void AUnitStaff::CmdLand(const AUnitBuilding&)
{
}

bool AUnitStaff::CmdCrashBalloon()
{
	return false;
}

void AUnitStaff::AllowUserControl(bool)
{
}

bool AUnitStaff::IsUserControlAllowed() const
{
	return false;
}

bool AUnitStaff::UserHasControl() const
{
	return false;
}

bool AUnitStaff::CmdRequestUserControl()
{
	return false;
}

void AUnitStaff::CmdRemoveUserControl()
{
}

const AServiceTarget* AUnitStaff::GetCurrentServiceTarget()
{
	return nullptr;
}

void AUnitStaff::OrdersBroken()
{
}

void AUnitStaff::HaveCleanedBuilding(AUnitBuilding*, float)
{
}

// Where it comes from

void AUnitStaff::FindClosestMapEdge(TVector3& result, const TVector3& position, float spread)
{
	const TVector2 size = GetMapSize();
	const float offset = jpog::GetGameRandom().GetFloat2() * spread;
	const float fromMiddleX = -(size.x / 2.0f) + position.x;
	const float fromMiddleZ = -(size.y / 2.0f) + position.z;
	const float limit = -TMath::FLOATEPSILON + std::max(std::fabs(fromMiddleX), std::fabs(fromMiddleZ));
	result.y = 0.0f;
	if (fromMiddleX >= limit || fromMiddleX <= -limit)
	{
		result.x = fromMiddleX >= limit ? size.x : 0.0f;
		result.z = position.z + offset;
	}
	if (fromMiddleZ >= limit || fromMiddleZ <= -limit)
	{
		result.x = position.x + offset;
		result.z = fromMiddleZ >= limit ? size.y : 0.0f;
	}
	TMath::Clip(result.x, 0.0f, size.x);
	TMath::Clip(result.z, 0.0f, size.y);
}

void AUnitStaff::FindMapArrivalPos(TVector3& result, const TVector3& position, float distance, float spread)
{
	struct Edge
	{
		TVector2 start;
		TVector2 direction;
		float length;
	};
	const TVector2 size = GetMapSize();
	const float radius = jpog::GetGameRandom().GetFloat2() * spread + distance;
	// Quirk `staff-edges`: as in the original, the last two edges start at (1, 1) instead of the far corner, so nobody
	// comes from there, and the lengths are those of the first map.
	static const Edge s_aEdges[] = {{TVector2::VEC_ZERO, TVector2::VEC_POSY, size.y},
	                                {TVector2::VEC_ZERO, TVector2::VEC_POSX, size.x},
	                                {TVector2(1.0f, 1.0f), TVector2::VEC_NEGX, size.x},
	                                {TVector2(1.0f, 1.0f), TVector2::VEC_NEGY, size.y}};
	for (const Edge& edge : s_aEdges)
	{
		float first = 0.0f;
		float second = 0.0f;
		const int count =
		    TMath::RayVsCircle2D(edge.start, edge.direction, TVector2(position.x, position.z), radius, first, second);
		const auto isOnEdge = [&edge](float place) { return place >= 0.0f && place <= edge.length; };
		const bool isFirst = count > 0 && isOnEdge(first);
		if (isFirst || (count == 2 && isOnEdge(second)))
		{
			const TVector2 place = edge.start + edge.direction * (isFirst ? first : second);
			result.Set(place.x, 0.0f, place.y);
			return;
		}
	}
	FindClosestMapEdge(result, position, spread);
}
