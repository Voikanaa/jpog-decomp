#include "game/AFlock.h"

#include "game/AFlockManager.h"
#include "game/ASaveData.h"
#include "game/ASteer.h"
#include "game/AUnitManager.h"
#include "game/AVisibleUnit.h"
#include "game/UnitLink.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TNodeList;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(AFlock, TObject)

namespace
{

constexpr float ALPHA_WEIGHT = 0.8f; // of the alpha's position and direction in the herd's
constexpr unsigned char DRIVE_FLEE = 0xB;

bool IsAlive(const AFlockUnit& member)
{
	const AUnit* unit = member.GetUnit();
	return unit && !unit->IsDying();
}

// Those that are saved.
bool IsSaved(const AFlockUnit& member)
{
	return IsAlive(member) && member.GetUnit()->IsSerialiseable();
}

void RemoveLast(TNodeList<AFlockUnit>& units)
{
	AFlockUnit* last = units.Last();
	if (AUnit* unit = last->GetUnit())
		unit->SetFlock(nullptr);
	units.Remove(last);
	delete last;
}

} // namespace

AFlockUnit::AFlockUnit(unsigned int id)
{
	AUnitManager::GetUnitManager()->UnitRetrieveByUID(id, m_pProxy);
}

AFlock::AFlock()
    : m_fCohesionRange(0.0f), m_fSeparationRange(0.0f), m_iMaxSize(1), m_eMode(), m_uiNeeds(0), m_iNeedCount(0)
{
}

AFlock::~AFlock()
{
	while (!m_oUnits.IsEmpty())
		RemoveLast(m_oUnits);
}

bool AFlock::Create(FLOCK_MODES mode, float cohesion, float separation, float radius, int maxSize)
{
	m_eMode = mode;
	m_fCohesionRange = cohesion;
	m_fSeparationRange = separation;
	m_fRadius = radius;
	m_iMaxSize = maxSize;
	return true;
}

bool AFlock::Serialise(ASaveData& data)
{
	data.StartSubSection("FlockGroup");
	int count = 0;
	for (const AFlockUnit* member = m_oUnits.Begin(); member != m_oUnits.End(); member = member->Next())
		if (IsSaved(*member))
			++count;
	data.PutValue("NumUnits", count);
	if (count > 0)
	{
		data.PutValue("Mode", static_cast<unsigned int>(m_eMode));
		data.PutValue("Cohesion", m_fCohesionRange);
		data.PutValue("Separation", m_fSeparationRange);
		data.PutValue("Radius", m_fRadius);
		data.PutValue("MaxSize", m_iMaxSize);
		data.PutValue("Centre", m_oCentreMass);
		data.PutValue("Alignment", m_oAlignment);
		for (AFlockUnit* member = m_oUnits.Begin(); member != m_oUnits.End(); member = member->Next())
			if (IsSaved(*member))
				AUnitManager::GetUnitManager()->SerialiseUnitProxy(data, member->m_pProxy);
	}
	data.EndSubSection("FlockGroup");
	return true;
}

bool AFlock::Deserialise(ASaveData& data)
{
	AUnitManager& manager = *AUnitManager::GetUnitManager();
	data.StartSubSection("FlockGroup");
	int count = 0;
	data.GetValue("NumUnits", count);
	if (count > 0)
	{
		unsigned int mode = 0;
		data.GetValue("Mode", mode);
		m_eMode = static_cast<FLOCK_MODES>(mode);
		data.GetValue("Cohesion", m_fCohesionRange);
		data.GetValue("Separation", m_fSeparationRange);
		data.GetValue("Radius", m_fRadius);
		data.GetValue("MaxSize", m_iMaxSize);
		data.GetValue("Centre", m_oCentreMass);
		data.GetValue("Alignment", m_oAlignment);
		Toshi::TManagedPtr<AUnitProxy> proxy;
		for (int i = 0; i < count; ++i)
		{
			manager.DeserialiseUnitProxy(data, proxy);
			AUnit* unit = proxy ? proxy->GetUnit() : nullptr;
			if (!unit)
				continue;
			unit->SetFlock(this);
			manager.GetFlockManager()->JoinFlock(this, unit->GetUID());
			if (i == 0)
				SetAlpha(unit->GetUID());
		}
	}
	data.EndSubSection("FlockGroup");
	return true;
}

void AFlock::RenderDebugData()
{
}

bool AFlock::AddUnitInternal(unsigned int id)
{
	if (FindUnit(id) || IsFlockFull())
		return false;
	m_oUnits.InsertTail(new AFlockUnit(id));
	return true;
}

bool AFlock::RemoveUnitInternal(unsigned int id)
{
	AFlockUnit* member = FindUnit(id);
	if (!member)
		return false;
	const bool isAlpha = member == m_oUnits.Begin();
	if (isAlpha)
		SetAlphaColoring(member, false);
	m_oUnits.Remove(member);
	delete member;
	if (isAlpha && !m_oUnits.IsEmpty())
	{
		if (const AUnit* next = m_oUnits.Begin()->GetUnit())
			SetAlpha(next->GetUID());
	}
	return true;
}

bool AFlock::AddFlock(AFlock* flock)
{
	while (!IsFlockFull() && !flock->m_oUnits.IsEmpty())
	{
		AFlockUnit* member = flock->m_oUnits.Last();
		flock->m_oUnits.Remove(member);
		m_oUnits.InsertTail(member);
		if (AUnit* unit = member->GetUnit()) // not checked in the original
			unit->SetFlock(this);
	}
	return true;
}

void AFlock::SetMaxFlockSize(int size)
{
	m_iMaxSize = size;
	while (m_iMaxSize < m_oUnits.Count())
		RemoveLast(m_oUnits);
}

int AFlock::GetMaxFlockSize() const
{
	return m_iMaxSize;
}

int AFlock::GetFlockSize() const
{
	return m_oUnits.Count();
}

bool AFlock::IsFlockFull() const
{
	return m_iMaxSize <= m_oUnits.Count();
}

TNodeList<AFlockUnit>& AFlock::GetFlockUnits()
{
	return m_oUnits;
}

bool AFlock::SetAlpha(unsigned int id)
{
	AFlockUnit* member = FindUnit(id);
	if (!member)
		return false;
	SetAlphaColoring(m_oUnits.Begin(), false);
	m_oUnits.Remove(member);
	m_oUnits.InsertHead(member);
	SetAlphaColoring(member, true);
	return true;
}

const AUnit* AFlock::GetAlphaUnit()
{
	return m_oUnits.IsEmpty() ? nullptr : m_oUnits.Begin()->GetUnit();
}

void AFlock::SetFlockMode(FLOCK_MODES mode)
{
	m_eMode = mode;
}

AFlock::FLOCK_MODES AFlock::GetFlockMode() const
{
	return m_eMode;
}

void AFlock::SetSeparationRange(float range)
{
	m_fSeparationRange = range;
}

float AFlock::GetSeparationRange() const
{
	return m_fSeparationRange;
}

void AFlock::SetCohesionRange(float range)
{
	m_fCohesionRange = range;
}

float AFlock::GetCohesionRange() const
{
	return m_fCohesionRange;
}

float AFlock::GetFlockRadius() const
{
	return m_fRadius;
}

void AFlock::CalcFlockGroupParams()
{
	m_oCentreMass = TVector3::VEC_ZERO;
	if (m_oUnits.IsEmpty())
	{
		m_oAlignment = TVector3::VEC_POSX;
		return;
	}
	m_oAlignment = TVector3::VEC_ZERO;
	int count = 0;
	for (const AFlockUnit* member = m_oUnits.Begin(); member != m_oUnits.End(); member = member->Next())
	{
		if (!IsAlive(*member))
			continue;
		ASteer& steer = member->GetUnit()->GetSteer();
		m_oCentreMass.Add(steer.GetPosition());
		m_oAlignment.Add(steer.GetFacingDir());
		++count;
	}
	if (count > 0)
	{
		m_oCentreMass.Divide(static_cast<float>(count));
		m_oAlignment.Divide(static_cast<float>(count));
	}
	if (AUnit* alpha = m_oUnits.Begin()->GetUnit())
	{
		m_oCentreMass.Multiply(1.0f - ALPHA_WEIGHT);
		m_oCentreMass.Add(alpha->GetSteer().GetPosition() * ALPHA_WEIGHT);
		m_oAlignment.Multiply(1.0f - ALPHA_WEIGHT);
		m_oAlignment.Add(alpha->GetSteer().GetFacingDir() * ALPHA_WEIGHT);
	}
}

const TVector3& AFlock::GetCentreMass()
{
	return m_oCentreMass;
}

const TVector3& AFlock::GetAlignmentDir()
{
	return m_oAlignment;
}

bool AFlock::IsWithinFlockMass(AUnit& unit)
{
	TVector3 offset = unit.GetSteer().GetPosition();
	offset.Subtract(m_oCentreMass);
	return offset.MagnitudeSq() < m_fRadius;
}

bool AFlock::CalcLocalParams(AUnit& unit, TVector3& direction)
{
	direction = TVector3::VEC_ZERO;
	if (unit.GetCurrentDrive() == DRIVE_FLEE)
		return false;

	TVector3 cohesion = TVector3::VEC_ZERO;
	TVector3 separation = TVector3::VEC_ZERO;
	TVector3 alignment = TVector3::VEC_ZERO;
	int cohesionCount = 0;
	int separationCount = 0;
	int count = 0;
	for (const AFlockUnit* member = m_oUnits.Begin(); member != m_oUnits.End(); member = member->Next())
	{
		if (!IsAlive(*member) || member->GetUnit()->GetUID() == unit.GetUID())
			continue;
		ASteer& steer = member->GetUnit()->GetSteer();
		TVector3 offset = steer.GetPosition();
		offset.Subtract(unit.GetSteer().GetPosition());
		const float distanceSq = offset.MagnitudeSq();
		offset.Normalise();
		const float cohesionSq = m_fCohesionRange * m_fCohesionRange;
		const float separationSq = m_fSeparationRange * m_fSeparationRange;
		if (cohesionSq < distanceSq)
		{
			cohesion.Add(offset * (cohesionSq / distanceSq));
			++cohesionCount;
		}
		else if (separationSq > distanceSq)
		{
			separation.Add(offset * -((separationSq - distanceSq) / separationSq));
			++separationCount;
		}
		alignment.Add(steer.GetFacingDir());
		++count;
	}

	if (cohesionCount > 0)
	{
		cohesion.Multiply(3.0f / static_cast<float>(cohesionCount));
		cohesion.Normalise();
	}
	if (separationCount > 0)
	{
		separation.Multiply(2.0f / static_cast<float>(separationCount));
		separation.Normalise();
	}
	if (count > 0)
	{
		alignment.Multiply(0.5f / static_cast<float>(count));
		alignment.Normalise();
	}
	direction = cohesion + separation + alignment;
	direction.y = 0.0f;
	direction.Normalise();
	return count > 0;
}

void AFlock::SetFlockNeed(unsigned char need, bool isSet)
{
	// Quirk `flock-need`: counts a need that is set twice twice.
	if (isSet)
	{
		m_uiNeeds = static_cast<unsigned char>(m_uiNeeds | need);
		++m_iNeedCount;
		return;
	}
	m_uiNeeds = static_cast<unsigned char>(m_uiNeeds & ~need);
	if (--m_iNeedCount == 0)
		ClearFlockTarget();
}

bool AFlock::GetFlockNeed(unsigned char need) const
{
	return (m_uiNeeds & need) != 0;
}

int AFlock::GetNeedCount() const
{
	return m_iNeedCount;
}

AUnit* AFlock::GetFlockTarget()
{
	return m_pTarget ? m_pTarget->GetUnit() : nullptr;
}

void AFlock::SetFlockTarget(unsigned int id)
{
	AUnitManager::GetUnitManager()->UnitRetrieveByUID(id, m_pTarget);
}

void AFlock::ClearFlockTarget()
{
	m_pTarget.Release();
}

AFlockUnit* AFlock::FindUnit(unsigned int id)
{
	for (AFlockUnit* member = m_oUnits.Begin(); member != m_oUnits.End(); member = member->Next())
	{
		const AUnit* unit = member->GetUnit();
		if (unit && unit->GetUID() == id)
			return member;
	}
	return nullptr;
}

bool AFlock::SetAlphaColoring(AFlockUnit* member, bool)
{
	AUnit* unit = member->GetUnit();
	if (!unit)
		return false;
	// Only units with a model are in herds.
	static_cast<AVisibleUnit*>(unit)->MoveUnderSceneGraphNode(jpog::GetFlockSceneNode());
	return true;
}
