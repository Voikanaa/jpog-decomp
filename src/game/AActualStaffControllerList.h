#pragma once

#include "common/layout.h"
#include "game/AServiceTarget.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TNodeList.h"

class AActualStaffController;
class ASaveData;
class AUnit;
class AUnitStaff;

// All staff of one kind in the park, by their buildings, and what they have to do (SimJP.exe).
class AActualStaffControllerList : public Toshi::TObject
{
public:
	// With separate priorities each building has its own for every target.
	AActualStaffControllerList(int maxControllers, bool haveSeparatePriorities);
	~AActualStaffControllerList() override;
	AActualStaffControllerList(const AActualStaffControllerList&) = delete;
	AActualStaffControllerList& operator=(const AActualStaffControllerList&) = delete;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	virtual void Create();
	virtual bool Serialise(ASaveData& data); // only the targets
	virtual bool Deserialise(ASaveData& data);
	virtual void StaffAdded();
	virtual void StaffRemoved();

	int AddController(AActualStaffController* controller); // returns its index
	void RemoveController(int index);
	AActualStaffController* GetController(int index);
	int GetMaxControllers();
	int GetNumControllers();
	int GetTotalNumStaff();
	AUnit* CreateNewStaff(int controller);
	// Gives each member of the staff to the function; true if it returned true for any.
	bool OperateOnStaff(bool(TSTDCALL* function)(AUnitStaff* staff));

	void AddServiceTarget(AServiceTarget* target); // takes it over, or deletes it if there is an equal one
	AServiceTarget* UpdateServiceTarget(AUnit* unit, AServiceTarget::TargetType type); // adds it if it is new
	void RemoveServiceTarget(AUnit* unit);
	void RemoveServiceTarget(const AServiceTarget* target);
	void RemoveServiceTarget(AServiceTarget* target); // the first one that is equal; the staff isn't told
	void UnclaimServiceTarget(AUnit* unit);
	const AServiceTarget* FindServiceTarget(AUnit* unit);
	const AServiceTarget* FindServiceTarget(AServiceTarget* target); // one that is equal
	int NumTargetsRemaining() const;
	int NumUnclaimedTargets() const;
	bool StaffRequestTask(AUnit& staff, int controller); // the most important one; false if there is none
	void UpdateAllServiceTargetPriorityModifiers();

	// For saved games: the number of a target; -1 for none.
	int GetSerialisationReference(AServiceTarget* target);
	AServiceTarget* DeserialiseLinkReference(int reference);

protected:
	virtual int CalculateBasePriority(const AServiceTarget* target) const = 0;
	virtual int CalculateBasePriority(const AUnit* unit, AServiceTarget::TargetType type) const = 0;
	virtual float CalculatePriorityModifier(AActualStaffController* controller, AUnit* unit) const = 0;
	virtual bool AssignStaffTask(AUnit& staff, AServiceTarget* target) = 0; // null if there is nothing to do
	virtual AUnit* CreateNewStaffAux(AActualStaffController* controller) = 0;

	bool ServiceTargetExists(AServiceTarget* target);

	AActualStaffController** m_apControllers; // null for those that are gone
	int m_iNumControllers;
	int m_iMaxControllers;
	bool m_bHaveSeparatePriorities;
	Toshi::TNodeList<AServiceTarget> m_oTargets;
	int m_iTotalNumStaff;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	AServiceTarget* AddServiceTarget(AUnit* unit, AServiceTarget::TargetType type);
	void SetServiceTargetPriorityModifiers(AServiceTarget* target);
	void ServiceTargetRemoved(AServiceTarget* target); // tells the staff that was on the way to it
};

JPOG_ASSERT_SIZE(AActualStaffControllerList, 0x28);
