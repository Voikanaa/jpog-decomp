#pragma once

#include "game/AUnitHelicopter.h"

class AShootingUnitComponent;
class PPropertyValue;

// What the helicopters of rangers and vets share (SimJP.exe): their tasks, the way back to the depot to refuel, control
// by the player and the shooter who sits in the door. What they do on a task is in Units.dll.
class AUnitHelicopterCommon : public AUnitHelicopter
{
public:
	enum ItemType : int // our names
	{
		ITEM_NONE,
		ITEM_SEDATIVE,
		ITEM_BULLET, // to retire dinosaurs
		ITEM_VACCINE,
		ITEM_HEALING,
		ITEM_LURE_HERBIVORE,
		ITEM_LURE_CARNIVORE,
		NUM_ITEM_TYPES
	};
	enum MiniGameFuncState : int // our names
	{
		MINIGAME_TASK_COMPLETED = 1,
		MINIGAME_TASK_CANCELLED = 2,
		MINIGAME_CONTROL_LOST = 4 // the tank is empty or the weather too bad
	};
	class MiniGameEvent
	{
	public:
		MiniGameFuncState m_eState;
	};

	AUnitHelicopterCommon();
	AUnitHelicopterCommon(const AUnitHelicopterCommon&) = delete;
	AUnitHelicopterCommon& operator=(const AUnitHelicopterCommon&) = delete;
	~AUnitHelicopterCommon() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	AUnitOrders* GetOrders() override;
	static AUnitOrders* TSTDCALL StaticGetOrders();
	AAccessorTable* GetAccessorTable() override;
	static AAccessorTable* TSTDCALL StaticGetAccessorTable();

	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	void PostDeserialiseLink() override;
	bool UserHasControl() const override;
	bool CmdRequestUserControl() override; // false if that isn't possible now
	void CmdRemoveUserControl() override;
	const AServiceTarget* GetCurrentServiceTarget() override;
	void OrdersBroken() override;
	bool AssignTask(const AServiceTarget* target) override; // returns to the depot if there is none
	void CmdIslandArrival(float time) override;
	void SetInCopterView(bool isOn) override;
	void ArrivalNotification() override; // protected in AUnitHelicopter

	virtual bool IsIdle() const; // it can get a task
	virtual void ClearTask();    // unless it is busy with it
	virtual void CmdReturnToDepot(bool isAnnounced);
	// For the mini games. These four do nothing here.
	virtual void CmdMiniGameGotoUnit(AUnit* unit);
	virtual void CmdMiniGameGotoPosition(const Toshi::TVector3& position);
	virtual void CmdMiniGameRescueUnit(AUnit* unit);
	virtual void CmdMiniGameDropArtifact(const Toshi::TVector3& position, int type);
	virtual void CmdMiniGameLand(const AUnitBuilding& building); // always on its depot
	virtual bool IsRescuingVisitor();

	void NotifyMiniGameFinished();
	bool IsMiniGameRefueling() const;
	bool IsMiniGameRefuelingFinished() const;
	Toshi::TEmitter<AUnitHelicopterCommon, MiniGameEvent>& GetMiniGameEmitter()
	{
		return m_oMiniGameEmitter;
	} // our name

	void SetUpgradeEnable(int upgrade, bool isEnabled); // one of ARangerControllerList
	bool IsMaintenanceNeeded() const;                   // of the depot, so it can't refuel
	void SetDepotNeedsMaintenance(bool isNeeded);
	// What it can still drop or shoot; -1 is no limit.
	int GetItemCount(ItemType item) const;
	void SetItemCount(ItemType item, int count);
	int GetDefaultItemCount(ItemType item) const;
	void SetDefaultItemCount(ItemType item, int count);

	// For the GUI: what it does, and what it says about that.
	void GetHelicopterTask(PPropertyValue& value);
	void GetHelicopterComment(PPropertyValue& value);

	bool IsOrderAllowed_Info();
	bool ExecuteOrder_Info();
	bool IsOrderAllowed_FlyControlOrder();
	bool ExecuteOrder_FlyControlOrder();
	bool IsOrderAllowed_JumpToRangerDepot();
	bool ExecuteOrder_JumpToRangerDepot();
	bool IsOrderAllowed_JumpToDinoVetDepot();
	bool ExecuteOrder_JumpToDinoVetDepot();

protected:
	// Our names; the values are those in saved games. The others are tasks of rangers and vets.
	enum State : int
	{
		STATE_IDLE = 0,
		STATE_ARRIVING = 1,
		STATE_USER_CONTROL = 2,
		STATE_RETURNING = 4,
		STATE_AT_DEPOT = 5,
		STATE_RETURNING_FROM_TASK = 13, // only in old saved games
		STATE_MINIGAME_LANDING = 26,
		STATE_MINIGAME_REFUELING = 27,
		STATE_READY = 28 // at the depot
	};
	enum Thought : int // our names
	{
		THOUGHT_IDLE = 0,
		THOUGHT_RETURNING_FOR_FUEL = 2,
		THOUGHT_RETURNING_FROM_STORM = 3,
		THOUGHT_RETURNING = 4,
		THOUGHT_AT_DEPOT = 5,
		THOUGHT_WAITING_FOR_WEATHER = 6,
		THOUGHT_REFUELING = 7,
		THOUGHT_ARRIVING = 20,
		THOUGHT_WAITING_FOR_REPAIR = 21,
		THOUGHT_PASSENGERS_LEAVE = 22,
		NUM_THOUGHTS = 23
	};

	void OnDestroy() override;
	void Imp_UpdateControl(float time) override;
	bool OnWeatherChanged(AWeatherManager* weather, AWeatherManager::AWeatherChangedEvent* event) override;
	virtual bool Imp_IsOrderAllowed_FlyControlOrder() const;
	virtual bool Imp_ExecuteOrder_FlyControlOrder();
	virtual bool Imp_IsOrderAllowed_JumpToRangerDepot();
	virtual bool Imp_IsOrderAllowed_JumpToDinoVetDepot();

	static void TSTDCALL InsertOrders();

	bool GetNextOrders();
	void UnclaimTask(); // another one can do it
	void TaskCompleted();
	void TaskInvalid();
	void AttachShooterUnit(AVisibleUnit* unit, const Toshi::TCString& locator);
	AVisibleUnit* DetachShooterUnit();
	AShootingUnitComponent* GetShooterComponent(); // null without a shooter
	Thought GetCurrentThought() const;
	void PlayVoiceOver(unsigned int sound);
	bool IsBusy() const;
	void SetBusyFlag();
	void ClearBusyFlag();
	void ThrowMiniGameEvent(MiniGameFuncState state);

	static AWeatherManager::WEATHERTYPE sm_eLastWeatherSoundPlayed;
	static AUnitOrders* ms_poUnitOrders;
	static const float sm_cfLandCooldownPeriod; // to fill the tank
	static const float sm_cfRequestCooldownPeriod;

	Toshi::TEmitter<AUnitHelicopterCommon, MiniGameEvent> m_oMiniGameEmitter;
	bool m_bUserControl;
	bool m_bShouldStayAtDepot;
	AServiceTarget* m_pServiceTarget;
	AVisibleUnit* m_pShooter;
	int m_eState; // a State, or a task's
	float m_fWaitCooldown;
	bool m_bMiniGameRunning;
	int m_aiItemCounts[NUM_ITEM_TYPES];
	int m_aiDefaultItemCounts[NUM_ITEM_TYPES];
	bool m_bBusy;
	bool m_bShouldReturnToDepot;
	bool m_bBadWeather; // too bad to fly
	bool m_bMaintenanceNeeded;
	float m_fPassengerWait; // until the next one gets out
	bool m_bMiniGameRefueling;
	bool m_bMiniGameRefueled;

private:
	bool DoAtDepotStuff(float time); // returns whether it is ready

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static const Toshi::TCString sm_coShooterPelvisLocatorName;
	static const int scm_aLocaleTasks[NUM_THOUGHTS]; // by the thought
	static const int scm_aLocaleComments[NUM_THOUGHTS];
	static AAccessorTable sm_oAccessorTable;
};

JPOG_ASSERT_SIZE(AUnitHelicopterCommon, 0x16C);
