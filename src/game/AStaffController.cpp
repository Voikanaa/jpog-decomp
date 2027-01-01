#include "game/AStaffController.h"

#include "game/ACommonBuildingComponent.h"
#include "game/AParkManager.h"
#include "game/AParkTime.h"
#include "game/ARootStateController.h"
#include "game/ASaveData.h"
#include "game/ASoundManager.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/ParkState.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

namespace
{

constexpr int COMMAND_YES = 0x12;
constexpr int COMMAND_NO = 0x13;
constexpr int SOUND_MESSAGE = 0x249;

AUnitBuilding& GetBuilding(AStaffController& controller)
{
	return *static_cast<AUnitBuilding*>(controller.GetOwner());
}

} // namespace

JPOG_DEFINE_CLASS_COMMON(AStaffController, AUnitComponent)
JPOG_DEFINE_CREATE_FUNCTIONS(AStaffController)

AAccessorTable AStaffController::sm_oAccessorTable;

void AStaffController::InitialiseStatic()
{
	sm_oAccessorTable.Initialise(nullptr);
	const auto addValue = [](const char* name, void (AStaffController::*get)(PPropertyValue&))
	{ sm_oAccessorTable.AddAccessor(name, static_cast<AAccessor::GetMethod>(get), nullptr, nullptr, nullptr); };
	addValue("NumStaff", &AStaffController::GetNumStaffAc);
	addValue("MinStaff", &AStaffController::GetMinStaffAc);
	addValue("MaxStaff", &AStaffController::GetMaxStaffAc);
	addValue("LastMonthProfit", &AStaffController::GetLastMonthProfit);
	addValue("NewMonthProfit", &AStaffController::GetNewMonthProfit);
	addValue("TotalProfit", &AStaffController::GetTotalProfit);
	addValue("LastMonthCost", &AStaffController::GetLastMonthCost);
	addValue("NewMonthCost", &AStaffController::GetNewMonthCost);
	addValue("TotalCost", &AStaffController::GetTotalCost);
	addValue("MonthlyCost", &AStaffController::GetMonthlyCost);

	const auto addButton = [](const char* name, void (AStaffController::*canPress)(bool&, bool&),
	                          void (AStaffController::*press)(const PPropertyValue&))
	{
		sm_oAccessorTable.AddAccessor(name, nullptr, nullptr, static_cast<AAccessor::CanModifyMethod>(canPress),
		                              static_cast<AAccessor::SetMethod>(press));
	};
	addButton("HireStaff", &AStaffController::CanHireStaffButton, &AStaffController::HireStaffButton);
	addButton("FireStaff", &AStaffController::CanFireStaffButton, &AStaffController::FireStaffButton);
	addButton("JumpToUnit", &AStaffController::CanJumpToButton, &AStaffController::JumpToButton);
}

void AStaffController::DeinitialiseStatic()
{
}

AStaffController::AStaffController()
    : AUnitComponent(true), m_iMinStaff(0), m_iMaxStaff(10), m_iNumStaff(0), m_fWages(0.0f), m_iLastMonthProfit(0),
      m_iNewMonthProfit(0), m_iTotalProfit(0), m_bFireStaffOnDamage(false)
{
}

AStaffController::~AStaffController() = default;

void AStaffController::Initialise(AUnit& owner, const PProperties* properties)
{
	AUnitComponent::Initialise(owner, properties);
	AUnitFactoryUnitType::GetUnitAttribute(m_iMinStaff, "MinStaff", properties);
	AUnitFactoryUnitType::GetUnitAttribute(m_iMaxStaff, "MaxStaff", properties);
	AUnitFactoryUnitType::GetUnitAttribute(m_fWages, "Wages", properties);
	m_iNumStaff = m_iMinStaff;
	int fireStaffOnDamage = 0;
	AUnitFactoryUnitType::GetUnitAttribute(fireStaffOnDamage, "FireStaffOnDamage", properties);
	if (fireStaffOnDamage != 0)
		m_bFireStaffOnDamage = true;
}

bool AStaffController::Serialise(ASaveData& data)
{
	data.PutValue("MinStaff", m_iMinStaff);
	data.PutValue("MaxStaff", m_iMaxStaff);
	data.PutValue("NumStaff", m_iNumStaff);
	data.PutValue("Wages", m_fWages);
	data.PutValue("LastMonthProfit", m_iLastMonthProfit);
	data.PutValue("NewMonthProfit", m_iNewMonthProfit);
	data.PutValue("TotalProfit", m_iTotalProfit);
	return true;
}

bool AStaffController::Deserialise(ASaveData& data)
{
	data.GetValue("MinStaff", m_iMinStaff);
	data.GetValue("MaxStaff", m_iMaxStaff);
	data.GetValue("NumStaff", m_iNumStaff);
	data.GetValue("Wages", m_fWages);
	data.GetValue("LastMonthProfit", m_iLastMonthProfit);
	data.GetValue("NewMonthProfit", m_iNewMonthProfit);
	data.GetValue("TotalProfit", m_iTotalProfit);
	return true;
}

void AStaffController::Imp_UpdateControl(float)
{
	if (m_bFireStaffOnDamage && GetBuilding(*this).IsDamagedStopWorking())
	{
		// Quirk `staff-fire-half`: the limit falls with each one, so as in the original only half of them go in one
		// update.
		for (int i = 0; i < m_iNumStaff - m_iMinStaff; ++i)
			StaffFire();
	}
	if (!AParkManager::GetParkTime()->IsNewMonth())
		return;
	const int wages = GetWagesPerMonth();
	if (wages > 0)
		GetBuilding(*this).GetCommonBuildingComponent()->HaveExpense(wages, APlayerInfo::MONEY_UPKEEP);
}

// Hiring and firing

bool AStaffController::CanHireStaff()
{
	return m_iNumStaff < m_iMaxStaff;
}

bool AStaffController::CanFireStaff()
{
	return m_iNumStaff > m_iMinStaff;
}

void AStaffController::StaffHire()
{
	if (m_iNumStaff >= m_iMaxStaff)
		return;
	StaffHireAux(m_iNumStaff);
	++m_iNumStaff;
}

void AStaffController::StaffFire()
{
	StaffFire(m_iNumStaff - 1);
}

void AStaffController::StaffFire(int index)
{
	if (m_iNumStaff <= m_iMinStaff)
		return;
	--m_iNumStaff;
	StaffFireAux(index, m_iNumStaff);
}

void AStaffController::StaffHireAux(int)
{
}

void AStaffController::StaffFireAux(int, int)
{
}

void AStaffController::DebugCreateAllSlaveUnits()
{
	const int count = m_iMaxStaff - m_iNumStaff;
	for (int i = 0; i < count; ++i)
		StaffHire();
}

int AStaffController::GetWagesPerMonth()
{
	return static_cast<int>(static_cast<float>(m_iNumStaff) * m_fWages);
}

int AStaffController::GetNumStaff()
{
	return m_iNumStaff;
}

int AStaffController::GetMaxStaff()
{
	return m_iMaxStaff;
}

int AStaffController::GetMinStaff()
{
	return m_iMinStaff;
}

bool AStaffController::CanJumpToStaff()
{
	return false;
}

void AStaffController::JumpToStaff()
{
}

// Accessors

AAccessorTable* AStaffController::GetAccessorTable()
{
	return &sm_oAccessorTable;
}

void AStaffController::HireStaffButton(const PPropertyValue&)
{
	if (GetBuilding(*this).IsDamagedStopWorking())
	{
		AUnitBuilding::TriggerDamagedStopWorkingPopup();
		return;
	}
	StaffHire();
	ASoundManager::GetInstance()->PlayVoice(static_cast<ASoundManager::VOICE>(5),
	                                        static_cast<ASoundManager::VOICETYPE>(6));
}

void AStaffController::FireStaffButton(const PPropertyValue&)
{
	Toshi::TLocale& locale = *Toshi::TSystem::GetLocale();
	const auto command = [](int value) { return static_cast<AGUICommands::eSimJPCommandEnum>(value); };
	AMessagePopupState* popup =
	    new AMessagePopupState(locale.Get(0x100A), locale.Get(0x149F), false, command(COMMAND_YES), command(COMMAND_NO),
	                           command(0), command(0), false, 60.0f);
	m_oFireListener.Connect(&popup->GetResponseEmitter(), this, OnFireConfirm, 0);
	jpog::GetRootStateController().GetCurrentGameState().TransferControl(popup);
	ASoundManager::GetInstance()->PlaySound(SOUND_MESSAGE);
}

bool AStaffController::OnFireConfirm(AStaffController* controller, AMessagePopupState*,
                                     AMessagePopupState::ResponseEvent* event)
{
	if (event->m_eCommand == static_cast<AGUICommands::eSimJPCommandEnum>(COMMAND_YES))
		controller->StaffFire();
	jpog::GetRootStateController().GetCurrentGameState().RemoveSelf();
	return true;
}

void AStaffController::JumpToButton(const PPropertyValue&)
{
	JumpToStaff();
}

void AStaffController::CanJumpToButton(bool& canDecrease, bool& canIncrease)
{
	canDecrease = canIncrease = CanJumpToStaff();
}

void AStaffController::CanFireStaffButton(bool& canDecrease, bool& canIncrease)
{
	canDecrease = canIncrease = CanFireStaff();
}

void AStaffController::CanHireStaffButton(bool& canDecrease, bool& canIncrease)
{
	canDecrease = canIncrease = CanHireStaff();
}

void AStaffController::GetMonthlyCost(PPropertyValue& value)
{
	value = GetWagesPerMonth();
}

void AStaffController::GetTotalCost(PPropertyValue& value)
{
	value = -m_iTotalProfit;
}

void AStaffController::GetNewMonthCost(PPropertyValue& value)
{
	value = -m_iNewMonthProfit;
}

void AStaffController::GetLastMonthCost(PPropertyValue& value)
{
	value = -m_iLastMonthProfit;
}

void AStaffController::GetTotalProfit(PPropertyValue& value)
{
	value = m_iTotalProfit;
}

void AStaffController::GetNewMonthProfit(PPropertyValue& value)
{
	value = m_iNewMonthProfit;
}

void AStaffController::GetLastMonthProfit(PPropertyValue& value)
{
	value = m_iLastMonthProfit;
}

void AStaffController::GetMaxStaffAc(PPropertyValue& value)
{
	value = m_iMaxStaff;
}

void AStaffController::GetMinStaffAc(PPropertyValue& value)
{
	value = m_iMinStaff;
}

void AStaffController::GetNumStaffAc(PPropertyValue& value)
{
	value = m_iNumStaff;
}
