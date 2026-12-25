#include "game/AActualStaffController.h"

#include "game/AActualStaffControllerList.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/ASaveData.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AUnitStaff.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TObject;

namespace
{

constexpr int CHANGE_COUNTDOWN = 4;

} // namespace

JPOG_DEFINE_CLASS(AActualStaffController, AStaffController)

AActualStaffController::AActualStaffController()
    : m_pList(nullptr), m_pStaff(nullptr), m_iIndex(0), m_iChangeCountdown(0)
{
}

AActualStaffController::~AActualStaffController()
{
	for (int i = 0; i < m_iNumStaff; ++i)
	{
		if (AUnitStaff* staff = GetStaff(i))
			staff->StaffFiredByDepot();
		m_pList->StaffRemoved();
	}
	delete[] m_pStaff;
	if (m_pList)
		m_pList->RemoveController(m_iIndex);
}

void AActualStaffController::Initialise(AUnit& owner, const PProperties* properties)
{
	AStaffController::Initialise(owner, properties);
	int type = 0;
	AUnitFactoryUnitType::GetUnitAttribute(type, "ControllerType", properties);
	m_pList = AParkManager::GetParkManager()->GetStaffControllerList(type);
	m_iIndex = m_pList->AddController(this);
	m_pStaff = new Toshi::TManagedPtr<AUnitProxy>[m_iMaxStaff];
}

void AActualStaffController::OnPostCreate()
{
	for (int i = 0; i < m_iNumStaff; ++i)
		StaffHireAux(i);
}

bool AActualStaffController::Serialise(ASaveData& data)
{
	AStaffController::Serialise(data);
	data.PutValue("NumStaff", m_iMaxStaff);
	AUnitManager::GetUnitManager()->SerialiseUnitProxyArray(data, m_pStaff, m_iMaxStaff);
	return true;
}

bool AActualStaffController::Deserialise(ASaveData& data)
{
	AStaffController::Deserialise(data);
	int count = 0; // the maximum in the saved game
	data.GetValue("NumStaff", count);
	delete[] m_pStaff;
	m_pStaff = new Toshi::TManagedPtr<AUnitProxy>[std::max(m_iMaxStaff, count)];
	AUnitManager::GetUnitManager()->DeserialiseUnitProxyArray(data, m_pStaff, count);
	m_iChangeCountdown = 0;
	for (int i = 0; i < m_iNumStaff; ++i)
		m_pList->StaffAdded();
	return true;
}

void AActualStaffController::Imp_UpdateControl(float time)
{
	AStaffController::Imp_UpdateControl(time);
	if (AParkManager::GetParkTime()->IsNewQuarterSecond() && m_iChangeCountdown > 0)
		--m_iChangeCountdown;
}

bool AActualStaffController::CanHireStaff()
{
	return AStaffController::CanHireStaff();
}

bool AActualStaffController::CanFireStaff()
{
	return AStaffController::CanFireStaff();
}

float AActualStaffController::GetPriorityModifier(AUnit*)
{
	return 1.0f;
}

bool AActualStaffController::HaveSeparatePriorities()
{
	return false;
}

bool AActualStaffController::StaffRequestTask(AUnit& staff)
{
	return m_pList->StaffRequestTask(staff, m_iIndex);
}

AUnitStaff* AActualStaffController::GetStaff(int index)
{
	return static_cast<AUnitStaff*>(AUnit::GetUnitFromProxy(m_pStaff[index]));
}

bool AActualStaffController::CanJumpToStaff()
{
	for (int i = 0; i < m_iNumStaff; ++i)
	{
		const AUnitStaff* staff = GetStaff(i);
		if (staff && staff->IsSelectable())
			return true;
	}
	return false;
}

void AActualStaffController::JumpToStaff()
{
	for (int i = 0; i < m_iNumStaff; ++i)
	{
		AUnitStaff* staff = GetStaff(i);
		if (staff && staff->IsSelectable())
		{
			staff->TransferControlJumpToUnit();
			return;
		}
	}
}

void AActualStaffController::StaffHireAux(int index)
{
	m_iChangeCountdown = CHANGE_COUNTDOWN;
	m_pStaff[index] = jpog::GetUnitProxy(*m_pList->CreateNewStaff(m_iIndex));
	m_pList->StaffAdded();
}

void AActualStaffController::StaffFireAux(int index, int last)
{
	m_iChangeCountdown = CHANGE_COUNTDOWN;
	if (AUnitStaff* staff = GetStaff(index))
		staff->StaffFiredByDepot();
	m_pStaff[index] = m_pStaff[last];
	m_pStaff[last] = nullptr;
	m_pList->StaffRemoved();
}

bool AActualStaffController::StaffFireRef(AUnitStaff* staff)
{
	for (int i = 0; i < m_iNumStaff; ++i)
	{
		if (GetStaff(i) == staff)
		{
			StaffFire(i);
			return true;
		}
	}
	return false;
}

// Also forgets others that are gone. As in the original, the list isn't told and still counts them.
void AActualStaffController::StaffDestroyed(AUnitStaff* staff)
{
	for (int i = 0; i < m_iNumStaff; ++i)
	{
		const AUnitStaff* other = GetStaff(i);
		if (other && other != staff)
			continue;
		--m_iNumStaff;
		m_pStaff[i] = m_pStaff[m_iNumStaff];
		m_pStaff[m_iNumStaff] = nullptr;
		--i;
	}
}
