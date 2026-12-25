#pragma once

#include "game/AAccessor.h"
#include "game/ANamedAnimation.h"
#include "game/APlayerInfo.h"
#include "game/AUnitComponent.h"

class ACommonBuildingData;
class ASeparateAnimation;
class AUnitBuilding;

// What all buildings have (SimJP.exe): health, dirt, how many used it and what it earned.
class ACommonBuildingComponent : public AUnitComponent
{
public:
	enum Path : int // our names
	{
		PATH_CLEAN, // for the cleaner
		PATH_HIDE,  // for visitors who fled into the building
		PATH_NONE = -1
	};

	ACommonBuildingComponent();
	~ACommonBuildingComponent() override;
	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Initialise(AUnit& owner, const PProperties* properties) override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	int GetPathCodeForName(const Toshi::TPCString& name) override;
	bool IsPathExitUnlocked(const AUnit& unit, int path) override; // visitors hide for a while
	float GetPathExitDelay(const AUnit& unit, int path) override;  // starts to clean
	void UnitExitedPath(AUnit& unit, int path) override;
	void UnitEnqueuedPath(AUnit& unit, int path) override;
	void UnitDequeuedPath(AUnit& unit, int path) override;
	int GetPopulation() const override;
	int GetCapacity() const override;
	AAccessorTable* GetAccessorTable() override;

	float GetHealthRatio() const;
	int GetMaxHealth() const;
	int GetHealth() const;
	void SetHealth(int health);
	void ChangeHealth(int change);
	void SetToFullHealth(); // also not very dirty

	bool IsCleanNowRequested() const;
	void SetCleanNowRequest(bool isRequested);
	float GetCleanPriority() const;
	void SetCleanPriority(float priority);
	float GetCleanliness() const; // from 0 to 1
	void AddDirtiness(float amount);
	void CleanBuilding();

	void ObtainProfitFromVisitor(int fee, int cost, AVisitorInterface& visitor);
	void HaveIncomeAndExpense(int income, int expense, APlayerInfo::MoneyType incomeType,
	                          APlayerInfo::MoneyType expenseType);
	void HaveIncomeAndExpenseAtPosition(int income, int expense, const Toshi::TVector3& position,
	                                    APlayerInfo::MoneyType incomeType, APlayerInfo::MoneyType expenseType);
	void HaveExpense(int amount, APlayerInfo::MoneyType type);
	void HaveIncome(int amount, APlayerInfo::MoneyType type);
	int GetLastMonthCost();
	int GetQuarterThroughput();
	int GetQuarterProfit();
	void AddSatChange(float satisfaction); // changes the average

	void UnitEnteredBuilding(AUnit& unit);
	void UnitExitedBuilding(AUnit& unit);
	bool IsDinosaurInside() const;
	// A building has either visitors who hide in it or others.
	bool CanHaveScaredVisitors();
	bool CanHaveNormalVisitors();
	void LockScaredVisitors(); // until all have left
	bool IsLockedScaredVisitors();

	ASeparateAnimation* GetStaffAnim(); // null if the building shows no staff
	void StaffAnimSetAutoBlend(bool isOn);
	void StaffAnimPlayNormal(bool isLooped);
	void StaffAnimPlayCower(bool isLooped);
	void StaffAnimStopNormal();
	void StaffAnimStopCower();

	const ACommonBuildingData* GetCommonData() const;
	ACommonBuildingData* GetCommonData();

	// For the accessors.
	void GetHealth(PPropertyValue& value);
	void GetCapacity(PPropertyValue& value);
	void GetPopulation(PPropertyValue& value);
	void GetAvIncSat(PPropertyValue& value);
	void GetCleanNowRequest(PPropertyValue& value);
	void GetCleanPriority(PPropertyValue& value);
	void GetCleanliness(PPropertyValue& value);
	void GetTotalThroughput(PPropertyValue& value);
	void GetNewMonthThroughput(PPropertyValue& value);
	void GetLastMonthThroughput(PPropertyValue& value);
	void GetTotalProfit(PPropertyValue& value);
	void GetNewMonthProfit(PPropertyValue& value);
	void GetLastMonthProfit(PPropertyValue& value);

protected:
	const Toshi::TClass* GetStaticDataClass() override;
	void Imp_UpdateControl(float time) override;

	static float sm_fDamageUpdateTime; // not used
	static const ANamedAnimation sm_oStaffCowerAnim;
	static const ANamedAnimation sm_oStaffCleanAnim;
	static AAccessorTable sm_oAccessorTable;
	static const float sm_cfCleanRequestLevel;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void DinosaurEntered(); // the first one drives out those who hide
	void DinosaurExited();

	enum Flags : unsigned char // our names
	{
		FLAG_CLEAN_NOW = 1,
		FLAG_LOCKED_SCARED_VISITORS = 2
	};

	int m_iLastMonthProfit;
	int m_iNewMonthProfit;
	int m_iQuarterProfit;
	int m_iTotalProfit;
	int m_iLastMonthThroughput;
	int m_iNewMonthThroughput;
	int m_iQuarterThroughput;
	int m_iTotalThroughput;
	float m_fCleanliness;
	float m_fAvIncSat; // the average change of the visitors' satisfaction
	int m_iPopulation;
	int m_iHealth;
	float m_fCleanPriority;
	unsigned char m_uiFlags;
	unsigned char m_uiDinoInsideCount;
	float m_fCowerTime; // until when visitors hide, -1 before the first wants to leave
};

JPOG_ASSERT_SIZE(ACommonBuildingComponent, 0x4C);
