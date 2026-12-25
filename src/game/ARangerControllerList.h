#pragma once

#include "game/AActualStaffControllerList.h"
#include "game/AMessagePopupState.h"
#include "toshi/kernel/TEvent.h"

// The helicopters of the ranger stations, what they have to do and their upgrades (SimJP.exe).
class ARangerControllerList : public AActualStaffControllerList
{
public:
	enum Upgrade : int // after their names in saved games
	{
		UPGRADE_HEALING_COMPOUND,
		UPGRADE_ENHANCED_ENGINE,
		UPGRADE_HEAVY_DUTY_BATTERY,
		UPGRADE_GYRO_STABILISER, // flies in heavy rain
		UPGRADE_SPRAY_SYSTEM,
		UPGRADE_RETIRE,
		UPGRADE_HEAL,
		UPGRADE_LURE,
		UPGRADE_AUTO_PILOT, // rescues visitors
		UPGRADE_COUNT
	};

	ARangerControllerList();
	~ARangerControllerList() override;

	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	void StaffAdded() override; // the first and the last one also change whether lures can be dropped
	void StaffRemoved() override;

	bool HaveUpgrade(Upgrade upgrade) const;
	void SetUpgrade(Upgrade upgrade, bool isOn); // also in the helicopters
	bool IsBadWeather() const;                   // for flying
	// Stores where the answer comes from, unless `emitter` is null.
	void ShowBadWeatherDialog(Toshi::TEmitter<AMessagePopupState, AMessagePopupState::ResponseEvent>** emitter);
	void AddServiceTargetWithDialog(AServiceTarget* target); // tells the player if the weather is bad

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

protected:
	int CalculateBasePriority(const AServiceTarget* target) const override;
	int CalculateBasePriority(const AUnit* unit, AServiceTarget::TargetType type) const override;
	float CalculatePriorityModifier(AActualStaffController* controller, AUnit* unit) const override;
	bool AssignStaffTask(AUnit& staff, AServiceTarget* target) override;
	AUnit* CreateNewStaffAux(AActualStaffController* controller) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static const char** ms_coUpgradeName;

	bool m_bLureDropEnabled;
	bool m_abHaveUpgrade[UPGRADE_COUNT];
};

JPOG_ASSERT_SIZE(ARangerControllerList, 0x34);
