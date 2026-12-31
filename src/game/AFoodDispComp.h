#pragma once

#include "common/layout.h"
#include "game/AAccessor.h"
#include "game/AUnitComponent.h"
#include "game/AVisFoodData.h"

class AUnitBuilding;
class AUnitFactoryUnitType;
class PPropertyValue;

namespace jpog::test
{
struct FoodDispenserAccess;
} // namespace jpog::test

// Feeds the dinosaurs: animals leave its building, or it throws bales of hay around it (SimJP.exe).
class AFoodDispComp : public AUnitComponent
{
public:
	AFoodDispComp();
	~AFoodDispComp() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Initialise(AUnit& owner, const PProperties* properties) override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	int GetPathCodeForName(const Toshi::TPCString& name) override;
	bool IsPathAllowed(const AUnit& unit, int path) override;
	void UnitExitedPath(AUnit& unit, int path) override; // the door closes soon
	AAccessorTable* GetAccessorTable() override;
	void DebugCreateAllSlaveUnits() override;

	const AVisFoodData* GetFoodDispData() const;
	AVisFoodData* GetFoodDispData();
	float GetCurrentFoodQuality() const;
	int GetCurrentFoodCost() const;
	float GetCurrentFoodDelay() const;
	const Toshi::TPCString& GetCurrentFoodCodeName() const; // the type of its units
	const Toshi::TLString& GetCurrentFoodName() const;
	int GetCurrentFoodType() const;
	float GetFrequency() const;

	void ReleaseFood();
	void ResetReleaseTime();
	void UpdateReleaseTime();
	void SpawnedUnitHasDied();

	// For the accessors.
	void GetCurrentFoodTypeScreenName(PPropertyValue& value);
	void CanModifyFoodType(bool& canDecrease, bool& canIncrease);
	void ModifyFoodType(const PPropertyValue& value); // the previous or the next
	void GetFrequency(PPropertyValue& value);
	void SetFrequency(const PPropertyValue& value);
	void CanModifyFrequency(bool& canDecrease, bool& canIncrease);
	void GetDispenseMode(PPropertyValue& value);
	void CanModifyDispenseMode(bool& canDecrease, bool& canIncrease);
	void ModifyDispenseMode(const PPropertyValue& value);
	void CanDispenseNow(bool& canDecrease, bool& canIncrease);
	void DispenseNow(const PPropertyValue& value);
	void GetDispenseCost(PPropertyValue& value);
	void SetUpgradeEnableFeedingSystem(const PPropertyValue& value);

protected:
	enum Flags : int // our names
	{
		FLAG_ENABLED = 0x1,
		FLAG_BUSY = 0x2, // until the next release is possible
		FLAG_CARNIVORES = 0x4,
		FLAG_THROWS = 0x8,
		FLAG_WAITING_FOR_DOOR = 0x10,
		FLAG_CHECKS_CHUTE = 0x20,
		FLAG_HAS_SPLITTER = 0x40
	};

	const Toshi::TClass* GetStaticDataClass() override;
	void Imp_UpdateControl(float time) override;

	bool GetFlag(Flags flag);
	void SetFlag(Flags flag, bool isSet);

	static AAccessorTable sm_oAccessorTable;
	static const float m_cfFreqNone;
	static const float s_cfNextReleaseDelay;
	static const float s_cfDoorClosedDelay;

private:
	friend struct jpog::test::FoodDispenserAccess;

	static constexpr int NUM_REGIONS = 8; // around the building, from +x towards +z; our name
	enum DispenseMode : int               // our names
	{
		MODE_MANUAL,
		MODE_AUTO
	};

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void StartReleaseFood();
	// Whether each of the places around it is blocked; the corners also are if a side next to them is.
	void DetermineValidRegions(bool* const isBlocked);
	bool GetRandomAngleInRegion(const bool* const isBlocked, float& angle); // false if all are blocked
	void SetDoorsOpen(bool isOpen);
	void WaitForDoor();
	bool IsDoorFinishedOpening();
	bool IsChuteObstructed();
	bool CheckForAutoRelease(); // hungry dinosaurs

	AUnitBuilding* GetBuilding();
	bool HasReachedLimit();
	void SetFlagBits(int flags, bool isSet);

	static const int ms_aiRegionXShift[NUM_REGIONS];
	static const int ms_aiRegionZShift[NUM_REGIONS];

	int m_iFoodType;
	float m_fFrequency;
	int m_iNumSpawned; // and still alive
	float m_fNextReleaseTime;
	int m_iUnknown20 = 0;
	int m_eMode;
	int m_iDoorAnim; // of the building, or -1
	float m_fAutoTime;
	bool m_bUnknown30;
	bool m_bUnknown31;
	float m_fThrowSpeed;
	float m_fThrowSpeedRandom;
	float m_fThrowUp;
	float m_fThrowUpRandom;
	float m_fThrowHeight;
	unsigned char m_ucFlags;
	bool m_bIsLeftFree; // only written: the two ways behind the splitter
	bool m_bIsRightFree;
	float m_fBusyTime;
	float m_fDoorTime;
	float m_fNextReleaseDelay;
	float m_fDoorClosedDelay;
};

JPOG_ASSERT_SIZE(AFoodDispComp, 0x5C);
