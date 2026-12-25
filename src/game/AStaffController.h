#pragma once

#include "game/AAccessor.h"
#include "game/AMessagePopupState.h"
#include "game/AUnitComponent.h"
#include "toshi/kernel/TEvent.h"

class PPropertyValue;

// How many people work for a building and what they cost (SimJP.exe).
class AStaffController : public AUnitComponent
{
public:
	AStaffController();
	~AStaffController() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Initialise(AUnit& owner, const PProperties* properties) override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	AAccessorTable* GetAccessorTable() override;
	void DebugCreateAllSlaveUnits() override; // hires as many as possible

	virtual bool CanHireStaff();
	virtual bool CanFireStaff();

	int GetWagesPerMonth();
	void StaffHire(); // if there is room for one more
	void StaffFire(); // the last one, if there are more than the minimum
	void StaffFire(int index);
	int GetNumStaff();
	int GetMaxStaff();
	int GetMinStaff();

	// For the accessors. Costs are negative profits.
	void HireStaffButton(const PPropertyValue& value);
	void FireStaffButton(const PPropertyValue& value); // asks first
	void JumpToButton(const PPropertyValue& value);
	void CanJumpToButton(bool& canDecrease, bool& canIncrease);
	void CanFireStaffButton(bool& canDecrease, bool& canIncrease);
	void CanHireStaffButton(bool& canDecrease, bool& canIncrease);
	void GetMonthlyCost(PPropertyValue& value);
	void GetTotalCost(PPropertyValue& value);
	void GetNewMonthCost(PPropertyValue& value);
	void GetLastMonthCost(PPropertyValue& value);
	void GetTotalProfit(PPropertyValue& value);
	void GetNewMonthProfit(PPropertyValue& value);
	void GetLastMonthProfit(PPropertyValue& value);
	void GetMaxStaffAc(PPropertyValue& value);
	void GetMinStaffAc(PPropertyValue& value);
	void GetNumStaffAc(PPropertyValue& value);

protected:
	void Imp_UpdateControl(float time) override;
	virtual bool CanJumpToStaff();
	virtual void JumpToStaff(); // selects the first one

	static bool TSTDCALL OnFireConfirm(AStaffController* controller, AMessagePopupState* popup,
	                                   AMessagePopupState::ResponseEvent* event);

	static AAccessorTable sm_oAccessorTable;

	int m_iMinStaff;
	int m_iMaxStaff;
	int m_iNumStaff;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	virtual void StaffHireAux(int index);
	virtual void StaffFireAux(int index, int last); // the last one takes its number

	float m_fWages;         // of each one, for a month
	int m_iLastMonthProfit; // these three stay 0
	int m_iNewMonthProfit;
	int m_iTotalProfit;
	bool m_bFireStaffOnDamage;
	Toshi::TListener<AStaffController, AMessagePopupState, AMessagePopupState::ResponseEvent> m_oFireListener;
};

JPOG_ASSERT_SIZE(AStaffController, 0x44);
