#include "game/AServiceTarget.h"

#include "game/ASaveData.h"
#include "game/ASteer.h"
#include "game/AUnit.h"
#include "game/AUnitManager.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

namespace
{

constexpr unsigned int FLAG_CLAIMED = 1;

} // namespace

JPOG_DEFINE_CLASS_WITH_VERSION(AServiceTarget, TObject, 0x10000)

AServiceTarget::AServiceTarget() : AServiceTarget(nullptr, static_cast<TargetType>(0), 0, 0)
{
}

AServiceTarget::AServiceTarget(AUnit* unit, TargetType type, int basePriority, int numModPriorities)
    : m_iBasePriority(basePriority), m_iMaxModPriorities(0), m_pModPriorities(nullptr), m_uiFlags(0), m_eType(type)
{
	if (unit)
		m_pUnit = jpog::GetUnitProxy(*unit);
	SetNumModPriorities(numModPriorities);
}

AServiceTarget::~AServiceTarget()
{
	delete[] m_pModPriorities;
}

bool AServiceTarget::Serialise(ASaveData& data)
{
	data.PutValue("BasePriority", m_iBasePriority);
	data.PutValue("MaxModPriorities", m_iMaxModPriorities);
	data.PutValue("ModPriority", m_pModPriorities, m_iMaxModPriorities);
	data.PutValue("Flags", m_uiFlags);
	data.PutValue("TargetType", static_cast<int>(m_eType));
	AUnitManager::GetUnitManager()->SerialiseUnitProxy(data, m_pUnit);
	return true;
}

bool AServiceTarget::Deserialise(ASaveData& data)
{
	data.GetValue("BasePriority", m_iBasePriority);
	int numModPriorities = 0;
	data.GetValue("MaxModPriorities", numModPriorities);
	SetNumModPriorities(numModPriorities);
	data.GetValue("ModPriority", m_pModPriorities, m_iMaxModPriorities);
	data.GetValue("Flags", m_uiFlags);
	int type = 0;
	data.GetValue("TargetType", type);
	m_eType = static_cast<TargetType>(type);
	AUnitManager::GetUnitManager()->DeserialiseUnitProxy(data, m_pUnit);
	return true;
}

bool AServiceTarget::IsMatch(AUnit* unit) const
{
	return GetUnit() == unit;
}

bool AServiceTarget::IsMatch(AServiceTarget& other) const
{
	return other.m_eType == m_eType && other.GetUnit() == GetUnit();
}

bool AServiceTarget::IsValid() const
{
	return GetUnit() != nullptr;
}

JPOG_CONST_RESULT TVector3 AServiceTarget::GetTargetPos() const
{
	if (IsUnitTarget() && IsValid())
		if (AUnit* unit = GetUnit())
			return unit->GetSteer().GetPosition();
	return TVector3::VEC_ZERO;
}

bool AServiceTarget::IsUnitTarget() const
{
	return true;
}

bool AServiceTarget::IsClaimed() const
{
	return (m_uiFlags & FLAG_CLAIMED) != 0;
}

void AServiceTarget::Claim()
{
	m_uiFlags |= FLAG_CLAIMED;
}

void AServiceTarget::Unclaim()
{
	m_uiFlags &= ~FLAG_CLAIMED;
}

void AServiceTarget::SetType(TargetType type)
{
	m_eType = type;
}

AServiceTarget::TargetType AServiceTarget::GetType() const
{
	return m_eType;
}

AUnit* AServiceTarget::GetUnit() const
{
	return m_pUnit ? m_pUnit->GetUnit() : nullptr;
}

int AServiceTarget::GetBasePriority() const
{
	return m_iBasePriority;
}

void AServiceTarget::SetBasePriority(int priority)
{
	m_iBasePriority = priority;
}

void AServiceTarget::SetNumModPriorities(int count)
{
	m_iMaxModPriorities = count;
	if (count <= 0)
		return;
	delete[] m_pModPriorities;
	m_pModPriorities = new float[count];
	std::fill_n(m_pModPriorities, count, 0.0f);
}

float AServiceTarget::GetModifiedPriority(int index)
{
	return IsClaimed() ? 0.0f : static_cast<float>(m_iBasePriority) * m_pModPriorities[index];
}

void AServiceTarget::SetPriorityModifier(int index, float value)
{
	m_pModPriorities[index] = value;
}
