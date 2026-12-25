#include "game/AActualStaffControllerList.h"

#include "game/AActualStaffController.h"
#include "game/AUnitStaff.h"
#include "game/SaveLists.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_ABSTRACT_CLASS(AActualStaffControllerList, TObject)

AActualStaffControllerList::AActualStaffControllerList(int maxControllers, bool haveSeparatePriorities)
    : m_apControllers(new AActualStaffController* [maxControllers] {}), m_iNumControllers(0),
      m_iMaxControllers(maxControllers), m_bHaveSeparatePriorities(haveSeparatePriorities), m_iTotalNumStaff(0)
{
}

AActualStaffControllerList::~AActualStaffControllerList()
{
	delete[] m_apControllers;
}

void AActualStaffControllerList::Create()
{
}

bool AActualStaffControllerList::Serialise(ASaveData& data)
{
	jpog::SaveList(data, m_oTargets);
	return true;
}

bool AActualStaffControllerList::Deserialise(ASaveData& data)
{
	m_oTargets.DeleteAll();
	jpog::LoadList(data, m_oTargets);
	return true;
}

// The staff

void AActualStaffControllerList::StaffAdded()
{
	++m_iTotalNumStaff;
}

void AActualStaffControllerList::StaffRemoved()
{
	--m_iTotalNumStaff;
}

int AActualStaffControllerList::AddController(AActualStaffController* controller)
{
	++m_iNumControllers;
	for (int i = 0; i < m_iMaxControllers; ++i)
	{
		if (m_apControllers[i])
			continue;
		m_apControllers[i] = controller;
		UpdateAllServiceTargetPriorityModifiers();
		return i;
	}
	return 0;
}

void AActualStaffControllerList::RemoveController(int index)
{
	m_apControllers[index] = nullptr;
	--m_iNumControllers;
}

AActualStaffController* AActualStaffControllerList::GetController(int index)
{
	return m_apControllers[index];
}

int AActualStaffControllerList::GetMaxControllers()
{
	return m_iMaxControllers;
}

int AActualStaffControllerList::GetNumControllers()
{
	return m_iNumControllers;
}

int AActualStaffControllerList::GetTotalNumStaff()
{
	return m_iTotalNumStaff;
}

AUnit* AActualStaffControllerList::CreateNewStaff(int controller)
{
	return CreateNewStaffAux(GetController(controller));
}

bool AActualStaffControllerList::OperateOnStaff(bool(TSTDCALL* function)(AUnitStaff* staff))
{
	bool result = false;
	for (int i = 0; i < m_iMaxControllers; ++i)
	{
		AActualStaffController* controller = m_apControllers[i];
		for (int j = 0; controller && j < controller->GetNumStaff(); ++j)
		{
			if (AUnitStaff* staff = controller->GetStaff(j))
				result |= function(staff);
		}
	}
	return result;
}

// What they have to do

void AActualStaffControllerList::AddServiceTarget(AServiceTarget* target)
{
	if (ServiceTargetExists(target))
	{
		delete target;
		return;
	}
	target->SetBasePriority(CalculateBasePriority(target));
	if (m_bHaveSeparatePriorities)
	{
		target->SetNumModPriorities(m_iMaxControllers);
		SetServiceTargetPriorityModifiers(target);
	}
	m_oTargets.InsertTail(target);
}

AServiceTarget* AActualStaffControllerList::AddServiceTarget(AUnit* unit, AServiceTarget::TargetType type)
{
	const int priority = CalculateBasePriority(unit, type);
	auto* target = new AServiceTarget(unit, type, priority, m_bHaveSeparatePriorities ? m_iMaxControllers : 0);
	if (m_bHaveSeparatePriorities)
		SetServiceTargetPriorityModifiers(target);
	m_oTargets.InsertTail(target);
	return target;
}

AServiceTarget* AActualStaffControllerList::UpdateServiceTarget(AUnit* unit, AServiceTarget::TargetType type)
{
	for (AServiceTarget* target = m_oTargets.Begin(); target != m_oTargets.End(); target = target->Next())
	{
		if (!target->IsMatch(unit))
			continue;
		target->SetBasePriority(CalculateBasePriority(unit, type));
		target->SetType(type);
		return target;
	}
	return AddServiceTarget(unit, type);
}

void AActualStaffControllerList::RemoveServiceTarget(AUnit* unit)
{
	AServiceTarget* next = nullptr;
	for (AServiceTarget* target = m_oTargets.Begin(); target != m_oTargets.End(); target = next)
	{
		next = target->Next();
		if (!target->IsMatch(unit))
			continue;
		m_oTargets.Remove(target);
		ServiceTargetRemoved(target);
		delete target;
	}
}

void AActualStaffControllerList::RemoveServiceTarget(const AServiceTarget* target)
{
	for (AServiceTarget* other = m_oTargets.Begin(); other != m_oTargets.End(); other = other->Next())
	{
		if (other != target)
			continue;
		m_oTargets.Remove(other);
		ServiceTargetRemoved(other);
		delete other;
		return;
	}
}

void AActualStaffControllerList::RemoveServiceTarget(AServiceTarget* target)
{
	for (AServiceTarget* other = m_oTargets.Begin(); other != m_oTargets.End(); other = other->Next())
	{
		if (!other->IsMatch(*target))
			continue;
		m_oTargets.Remove(other);
		delete other;
		return;
	}
}

void AActualStaffControllerList::ServiceTargetRemoved(AServiceTarget* target)
{
	for (int i = 0; i < m_iMaxControllers; ++i)
	{
		AActualStaffController* controller = m_apControllers[i];
		for (int j = 0; controller && j < controller->GetNumStaff(); ++j)
		{
			AUnitStaff* staff = controller->GetStaff(j);
			if (staff && staff->GetCurrentServiceTarget() == target)
				staff->OrdersBroken();
		}
	}
}

void AActualStaffControllerList::UnclaimServiceTarget(AUnit* unit)
{
	for (AServiceTarget* target = m_oTargets.Begin(); target != m_oTargets.End(); target = target->Next())
	{
		if (target->IsMatch(unit))
			target->Unclaim();
	}
}

const AServiceTarget* AActualStaffControllerList::FindServiceTarget(AUnit* unit)
{
	for (AServiceTarget* target = m_oTargets.Begin(); target != m_oTargets.End(); target = target->Next())
	{
		if (target->IsMatch(unit))
			return target;
	}
	return nullptr;
}

const AServiceTarget* AActualStaffControllerList::FindServiceTarget(AServiceTarget* target)
{
	for (AServiceTarget* other = m_oTargets.Begin(); other != m_oTargets.End(); other = other->Next())
	{
		if (other->IsMatch(*target))
			return other;
	}
	return nullptr;
}

bool AActualStaffControllerList::ServiceTargetExists(AServiceTarget* target)
{
	return FindServiceTarget(target) != nullptr;
}

int AActualStaffControllerList::NumTargetsRemaining() const
{
	return m_oTargets.Count();
}

int AActualStaffControllerList::NumUnclaimedTargets() const
{
	int count = 0;
	for (const AServiceTarget* target = m_oTargets.Begin(); target != m_oTargets.End(); target = target->Next())
	{
		if (!target->IsClaimed())
			++count;
	}
	return count;
}

bool AActualStaffControllerList::StaffRequestTask(AUnit& staff, int controller)
{
	AServiceTarget* best = nullptr;
	float bestPriority = 0.0f;
	AServiceTarget* next = nullptr;
	for (AServiceTarget* target = m_oTargets.Begin(); target != m_oTargets.End(); target = next)
	{
		next = target->Next();
		if (target->IsClaimed())
			continue;
		if (!target->IsValid())
		{
			m_oTargets.Remove(target);
			ServiceTargetRemoved(target);
			delete target;
			continue;
		}
		const float priority = m_bHaveSeparatePriorities ? target->GetModifiedPriority(controller)
		                                                 : static_cast<float>(target->GetBasePriority());
		if (bestPriority < priority)
		{
			best = target;
			bestPriority = priority;
		}
	}
	if (!AssignStaffTask(staff, best))
		return false;
	best->Claim();
	return true;
}

void AActualStaffControllerList::UpdateAllServiceTargetPriorityModifiers()
{
	if (!m_bHaveSeparatePriorities)
		return;
	for (AServiceTarget* target = m_oTargets.Begin(); target != m_oTargets.End(); target = target->Next())
		SetServiceTargetPriorityModifiers(target);
}

void AActualStaffControllerList::SetServiceTargetPriorityModifiers(AServiceTarget* target)
{
	for (int i = 0; i < m_iMaxControllers; ++i)
	{
		if (!m_apControllers[i])
			continue;
		AUnit* unit = target->IsUnitTarget() ? target->GetUnit() : nullptr;
		if (unit)
			CalculatePriorityModifier(m_apControllers[i], unit);
		// The original doesn't use the result, so the distance doesn't matter.
		target->SetPriorityModifier(i, 1.0f);
	}
}

int AActualStaffControllerList::GetSerialisationReference(AServiceTarget* target)
{
	int index = 0;
	for (AServiceTarget* other = m_oTargets.Begin(); other != m_oTargets.End(); other = other->Next())
	{
		if (other == target)
			return index;
		++index;
	}
	return -1;
}

AServiceTarget* AActualStaffControllerList::DeserialiseLinkReference(int reference)
{
	if (reference < 0)
		return nullptr;
	int index = 0;
	for (AServiceTarget* target = m_oTargets.Begin(); target != m_oTargets.End(); target = target->Next())
	{
		if (index == reference)
			return target;
		++index;
	}
	return nullptr;
}
