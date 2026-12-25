#include "game/ARoadSegment.h"

#include "game/ARoadPoint.h"
#include "game/ASteer.h"
#include "game/AUnitManager.h"
#include "game/AVisitorInterface.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/render/DefineClass.h"

#include <cmath>
#include <cstdlib>

using Toshi::TClass;
using Toshi::TNodeList;
using Toshi::TNodeWrapper;
using Toshi::TObject;

JPOG_DEFINE_CLASS_WITH_VERSION(ARoadSegment, TObject, 0x10000)

const unsigned char ARoadSegment::MAX_USERS = 10;

ARoadSegment::ARoadSegment() : m_apEnds{}, m_ucNumUsers(0), m_pDecal(nullptr) // the original forgets the decal
{
}

ARoadSegment::ARoadSegment(ARoadPoint* first, ARoadPoint* second) : ARoadSegment()
{
	SetSegment(first, second);
}

ARoadSegment::~ARoadSegment()
{
	EjectAllUsers();
	jpog::DestroyDecal(m_pDecal);
}

void ARoadSegment::SetSegment(ARoadPoint* first, ARoadPoint* second)
{
	jpog::DestroyDecal(m_pDecal);
	m_apEnds[0] = first;
	m_apEnds[1] = second;
	m_pDecal = nullptr;
}

ARoadPoint* ARoadSegment::GetEnd(int index)
{
	return m_apEnds[index];
}

ARoadPoint* ARoadSegment::GetOtherEnd(const ARoadPoint* end) const
{
	return end == m_apEnds[0] ? m_apEnds[1] : m_apEnds[0];
}

bool ARoadSegment::IsOneEnded()
{
	return !m_apEnds[0] || !m_apEnds[1];
}

float ARoadSegment::GetLength() const
{
	constexpr float SQRT_2 = 1.41421354f;

	const ARoadPoint::RoadPosition& first = m_apEnds[0]->GetPosition();
	const ARoadPoint::RoadPosition& second = m_apEnds[1]->GetPosition();
	const int x = second.m_sX - first.m_sX;
	const int z = second.m_sZ - first.m_sZ;
	if (x == 0)
		return static_cast<float>(std::abs(z));
	if (z == 0)
		return static_cast<float>(std::abs(x));
	return std::fabs(static_cast<float>(x) * SQRT_2); // roads are straight or diagonal
}

ARoadPoint* ARoadSegment::GetOtherIntersection(const ARoadPoint& end) const
{
	int distance;
	return GetOtherIntersection(end, distance);
}

ARoadPoint* ARoadSegment::GetOtherIntersection(const ARoadPoint& end, int& distance) const
{
	distance = 0;
	const ARoadSegment* segment = this;
	const ARoadPoint* from = &end;
	for (;;)
	{
		ARoadPoint* to = segment->GetOtherEnd(from);
		++distance;
		if (!to || to->IsIntersection())
			return to;
		segment = to->GetOtherSegment(*segment);
		if (!segment)
			return nullptr;
		from = to;
	}
}

int ARoadSegment::GetUserCount() const
{
	return m_ucNumUsers;
}

float ARoadSegment::GetUserRatio() const
{
	return static_cast<float>(m_ucNumUsers) / static_cast<float>(MAX_USERS);
}

float ARoadSegment::GetOtherUsersRatio() const
{
	if (m_ucNumUsers == 0)
		return 0.0f;
	return static_cast<float>(m_ucNumUsers - 1) / static_cast<float>(MAX_USERS - 1);
}

bool ARoadSegment::IsFull() const
{
	return m_ucNumUsers == MAX_USERS;
}

bool ARoadSegment::IsEmpty() const
{
	return m_ucNumUsers == 0;
}

void ARoadSegment::IncrementUserCount()
{
	++m_ucNumUsers;
}

void ARoadSegment::DecrementUserCount()
{
	--m_ucNumUsers;
}

void ARoadSegment::EjectAllUsers()
{
	TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
		if (!unit->IsDying())
			unit->GetSteer().RoadSegmentInvalidated(this);
}

AUnit* ARoadSegment::ChooseUnitOnSegment() const
{
	if (m_ucNumUsers == 0)
		return nullptr;
	TNodeList<TNodeWrapper<AUnit>> units;
	AUnitManager::GetUnitManager()->FindUnitsOnRoadSegment(*this, units);
	return GetRandomUnitFromList(units);
}

AVisitorInterface* ARoadSegment::ChooseVisitorToDieOnSegment(AUnit* killer) const
{
	if (m_ucNumUsers == 0)
		return nullptr;
	TNodeList<TNodeWrapper<AUnit>> units;
	AUnitManager::GetUnitManager()->FindUnitsOnRoadSegment(*this, units);
	CullNonVisitorsFromList(units);
	AUnit* victim = GetRandomUnitFromList(units);
	for (TNodeWrapper<AUnit>* node = units.Begin(); node != units.End(); node = node->Next())
		if (node->m_pObject != victim)
			node->m_pObject->UndoChooseUnitToDie();
	if (victim)
		victim->ChooseUnitToDie(killer);
	return static_cast<AVisitorInterface*>(victim);
}

void ARoadSegment::AddNotifyUnit(const AUnit& unit)
{
	m_oNotifyUnits.InsertTail(new jpog::RoadNotifyUnit(jpog::GetUnitProxy(unit)));
}

AUnit* ARoadSegment::GetRandomUnitFromList(const TNodeList<TNodeWrapper<AUnit>>& units) const
{
	if (units.IsEmpty()) // the original reads the list as a node
		return nullptr;
	const int index = jpog::GetGameRandom().GetInt(units.Count());
	TNodeWrapper<AUnit>* node = units.Begin();
	for (int i = 0; i < index; ++i)
		node = node->Next();
	return node->m_pObject;
}

void ARoadSegment::CullNonVisitorsFromList(TNodeList<TNodeWrapper<AUnit>>& units) const
{
	for (TNodeWrapper<AUnit>* node = units.Begin(); node != units.End();)
	{
		TNodeWrapper<AUnit>* next = node->Next();
		if (!node->m_pObject->IsVisitor())
		{
			units.Remove(node);
			delete node; // the original forgets it
		}
		node = next;
	}
}

void ARoadSegment::Draw(ARoadPoint*)
{
}

bool ARoadSegment::GetFlag(FLAGS) const
{
	return false;
}

void ARoadSegment::SetFlag(FLAGS, bool)
{
}
