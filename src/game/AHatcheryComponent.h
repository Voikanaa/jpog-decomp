#pragma once

#include "common/layout.h"
#include "game/AAccessor.h"
#include "game/ADinoConstants.h"
#include "game/AUnitComponent.h"
#include "game/AUnitProxy.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/containers/TManagedPtr.h"

#include <memory>

class ADinoInfo;
class AUnitBuilding;
class PPropertyValue;

// Hatches dinosaurs in a building (SimJP.exe): up to five of a species that the player chooses, or as many as the
// population control wants of each species.
class AHatcheryComponent : public AUnitComponent
{
public:
	AHatcheryComponent();
	~AHatcheryComponent() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Initialise(AUnit& owner, const PProperties* properties) override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	int GetPathCodeForName(const Toshi::TPCString& name) override;
	// Dinosaurs grow before they come out.
	bool IsPathEntryUnlocked(const AUnit& unit, int path) override;
	bool IsPathExitUnlocked(const AUnit& unit, int path) override;
	void UnitEnteredPath(AUnit& unit, int path) override;
	void UnitExitedPath(AUnit& unit, int path) override;
	AAccessorTable* GetAccessorTable() override;

	void RefreshDinoType(); // after the DNA has changed
	const ADinoInfo* GetCurrentDinoInfo() const;
	int GetCurrentDinoType() const; // in the ADinoList, -1 for none
	bool IsValidCurrentDinoType() const;
	int GetMaxDinoTypes() const;
	int GetNumberDemanded() const;
	bool GetGrowthAcceleratorActive();
	bool IsDinoProductionEnabled() const;
	void SetDinoProductionEnabled(bool isEnabled);
	void SetIncubationMult(float factor);

	void SetDinoPopControlEnabled(bool isEnabled);
	void SetPopControlledType(int type, int count); // how many of them there should be

	// For the accessors.
	void GetCurrentDinoClass(PPropertyValue& value);
	void CanModifyCurrentDinoClass(bool& canDecrease, bool& canIncrease);
	void ModifyCurrentDinoClass(const PPropertyValue& value); // the previous or the next
	void GetCurrentDinoType(PPropertyValue& value);
	void CanModifyCurrentDinoType(bool& canDecrease, bool& canIncrease);
	void ModifyCurrentDinoType(const PPropertyValue& value);
	void GetCurrentDinoNumber(PPropertyValue& value);
	void SetCurrentDinoNumber(const PPropertyValue& value);
	void CanModifyCurrentDinoNumber(bool& canDecrease, bool& canIncrease);
	void ModifyCurrentDinoNumber(const PPropertyValue& value);
	void GetNotifyMode(PPropertyValue& value);
	void CanModifyNotifyMode(bool& canDecrease, bool& canIncrease);
	void ModifyNotifyMode(const PPropertyValue& value);
	void GetProgress(PPropertyValue& value);
	void GetActivateToggle(PPropertyValue& value);
	void SetActivateToggle(const PPropertyValue& value);
	void CanModifyActivateToggle(bool& canDecrease, bool& canIncrease);
	void SetGrowthAccelerator(const PPropertyValue& value);
	void SetLethalGene(const PPropertyValue& value); // does nothing
	void SetVaccinationUpgrade(const PPropertyValue& value);

protected:
	void Imp_UpdateControl(float time) override;

	static AAccessorTable sm_oAccessorTable;

private:
	enum NotifyMode : int // our names
	{
		NOTIFY_NEVER,
		NOTIFY_HATCHED
	};
	// The dinosaurs of a species that were made for the population control.
	struct Population : Toshi::TArray<Toshi::TManagedPtr<AUnitProxy>>
	{
		Population() : TArray(10, 0) {}
	};

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	bool TimsIsValidDinoType(int type) const; // of any class
	bool IsValidDinoType(int type) const;
	int GetNextDinoType(int type) const; // the same if there is none
	int GetPreviousDinoType(int type) const;
	void ReleaseDinosaurBatch();
	void ReleaseDinosaur();
	float GetProgress(); // from 0 to 1
	void ResetDinoSettings();
	void ResetDinoTime(bool isAnnounced);
	void PlayFeedingAnimation();
	void ForceOpenDoors(bool isOpen, const ADinoInfo* dinosaur);
	void InitNextPopControlDino();
	void ResetDinoPopLists();
	int NumPopControlDinosRequired(int type);
	void UpdateDinoPopList();
	void ChangeNumberDemanded(int count, bool isPaid, bool showsWarning);
	void RefundDinoCost(int amount);
	void DinoCostHit();                // does nothing
	void CancelDinoProductionRebate(); // does nothing

	AUnitBuilding* GetBuilding();

	bool m_bVaccinates;
	ADinoConstants::DinoClass m_eCurrentDinoClass;
	int m_iCurrentDinoType;
	int m_iNumberDemanded;
	NotifyMode m_eNotifyMode;
	float m_fNextReleaseTime;
	int m_iCarnAuxPlayItem; // animals that are fed to them, of the building's AAuxAestheticComponent
	int m_iHerbAuxPlayItem;
	float m_fLastAuxPlayTime;
	float m_fAuxPlayTimePeriod;
	int m_iTopGrateAnim; // of the building; for large dinosaurs
	int m_iMainDoorAnim;
	int m_iDinoCostPaid;
	int m_iDinoCostTotal;
	float m_fCostHitTime;
	int m_iBatchLeft;
	float m_fBatchTime;
	float m_fGrowTime; // when the last one is grown
	bool m_bGrowthAccelerator;
	bool m_bEnableDinoProduction;
	bool m_bDinoPopControlEnabled;
	bool m_bHasDinoType; // since RefreshDinoType
	float m_fIncubationMult;
	int m_iNumDinoTypes;
	Toshi::TArray<int> m_aiPopControl; // how many there should be of each species
	std::unique_ptr<Population[]> m_aPopulations;
};

JPOG_ASSERT_SIZE(AHatcheryComponent, 0x78);
