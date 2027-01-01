#pragma once

#include "game/AAccessor.h"
#include "game/AInteriorNetworkNames.h"
#include "game/AMessagePopupState.h"
#include "game/AUnitStaff.h"
#include "game/AVisitorNameInfo.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TEvent.h"

class AActualStaffController;
class ARoadPoint;

namespace jpog
{

// Walks over the roads and cleans them and the buildings, and returns to its depot when it carries too much rubbish
// (Units.dll).
class AUnitCleaner : public AUnitStaff
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AUnitOrders* GetOrders() override;
	void GetStats(Statistic* statistics, float* values, unsigned int* count, int max) const override;
	bool IsUnitDead() const override { return HasFlag(FLAG_DEAD); }
	void UnitHasExitedBuilding(AUnit& building, LeaveBuildingReason reason) override;
	void HurtUnit(float amount, UnitHurtType type, AUnit* attacker) override; // it always dies
	bool ChooseUnitToDie(AUnit* killer) override;                             // panics instead
	void UndoChooseUnitToDie() override {}
	bool IsUnitWaitingToDie() const override { return false; }
	bool IsUnitAttached() const override { return m_bIsAttached; }
	void SetUnitIsAttached(bool isAttached) override { m_bIsAttached = isAttached; }
	void MakePanic(AUnit* cause) override;
	void StopPanic() override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	void OnParkEmergencyModeChange(bool isEmergency) override;
	void OnDestroy() override;
	float GetAutoWalkSpeedModifier() override;
	void OrdersBroken() override;
	void FireStaff() override;
	void StaffFiredByDepot() override;
	void HaveCleanedBuilding(AUnitBuilding* building, float dirt) override;

protected:
	bool OnCreate() override;
	void Imp_UpdateControl(float time) override;
	AAccessorTable* GetAccessorTable() override { return &sm_oAccessorTable; }
	Toshi::TClass& GetSteerClass() const override;
	void GetSceneGraphType(bool& hasShadow, int& kind) override;

private:
	enum CleanerFlags : unsigned char // our names, as most below
	{
		FLAG_FIRED = 0x1,
		FLAG_HAS_TASK = 0x2, // on the way to a building that it has to clean
		FLAG_CLEANING = 0x4, // the road where it stands
		FLAG_RETURNING = 0x8,
		FLAG_PANIC = 0x10,
		FLAG_DEAD = 0x20,
		FLAG_OFF_ROAD = 0x40,
		FLAG_STUCK = 0x80 // off the road and far from any other. The second time it dies.
	};

	bool HasFlag(unsigned int flag) const { return (m_uiCleanerFlags & flag) != 0; }
	void SetFlag(unsigned int flag, bool isSet);
	void Die();

	bool IsOrderAllowed_Info() { return true; }
	bool ExecuteOrder_Info();
	bool IsOrderAllowed_JumpToDepot() { return true; }
	bool ExecuteOrder_JumpToDepot();
	bool IsOrderAllowed_Fire() { return !HasFlag(FLAG_FIRED); }
	bool ExecuteOrder_Fire();
	static AUnitOrders* TSTDCALL StaticGetOrders();
	static bool TSTDCALL OnFireResponse(AUnitCleaner* cleaner, AMessagePopupState* popup,
	                                    AMessagePopupState::ResponseEvent* event);

	void GetName(PPropertyValue& value);
	void GetAge(PPropertyValue& value);
	void GetWage(PPropertyValue& value);
	void GetSkill(PPropertyValue& value);
	void GetTask(PPropertyValue& value);
	void GetComment(PPropertyValue& value);

	int GetSkillLevel() const; // from 0 to 3, after the time that it has worked
	int GetTaskIndex();
	AActualStaffController* GetController(); // of its depot; null without a depot
	void DropTask();
	void ReturnToDepot();
	bool WalkToDepot(AInteriorNetworkNames::NetworkTypes network);
	void Wander();              // along the roads, the dirty ones first
	bool AddDirt(float amount); // true if it returns to the depot with it
	void LookForCarnivore();
	void UpdateOnRoad();      // while it walks
	void UpdateAtTarget();    // when it has arrived
	void ConnectToNearRoad(); // when it is off the road
	static bool IsBeingCleaned(const ARoadPoint& point);

	static AUnitOrders* ms_poOrders;
	static AAccessorTable sm_oAccessorTable;

	float m_fSpawnTime = 0.0f;
	float m_fDirt = 0.0f; // a full load is 1
	float m_fTimeToLook = 8.0f;
	AVisitorNameInfo m_oName;
	unsigned char m_uiCleanerFlags = 0;
	unsigned char m_uiStateTime = 0; // in seconds, until the end of a panic, until the body disappears...
	bool m_bIsAttached = false;
	Toshi::TListener<AUnitCleaner, AMessagePopupState, AMessagePopupState::ResponseEvent> m_oPopupListener;
};

} // namespace jpog
