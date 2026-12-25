#pragma once

#include "game/AStaffController.h"
#include "toshi/kernel/containers/TManagedPtr.h"

class AActualStaffControllerList;
class AUnitProxy;
class AUnitStaff;

// The staff of a building that are units in the park (SimJP.exe): cleaners, rangers and vets. The list of their kind
// makes them and gives them something to do.
class AActualStaffController : public AStaffController
{
public:
	AActualStaffController();
	~AActualStaffController() override; // fires all
	AActualStaffController(const AActualStaffController&) = delete;
	AActualStaffController& operator=(const AActualStaffController&) = delete;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Initialise(AUnit& owner, const PProperties* properties) override;
	void OnPostCreate() override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	bool CanHireStaff() override;
	bool CanFireStaff() override;

	virtual float GetPriorityModifier(AUnit* unit); // not used
	virtual bool HaveSeparatePriorities();          // not used

	bool StaffRequestTask(AUnit& staff);  // true if there is something to do
	bool StaffFireRef(AUnitStaff* staff); // false if it isn't one of them
	void StaffDestroyed(AUnitStaff* staff);
	AUnitStaff* GetStaff(int index); // null if it is gone

protected:
	void Imp_UpdateControl(float time) override;
	bool CanJumpToStaff() override;
	void JumpToStaff() override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void StaffHireAux(int index) override;
	void StaffFireAux(int index, int last) override;

	AActualStaffControllerList* m_pList;
	Toshi::TManagedPtr<AUnitProxy>* m_pStaff; // room for the maximum
	int m_iIndex;                             // in the list
	int m_iChangeCountdown;                   // quarters of a second since someone came or went, from 4; not used
};

JPOG_ASSERT_SIZE(AActualStaffController, 0x54);
