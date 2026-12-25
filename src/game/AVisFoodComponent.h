#pragma once

#include "game/ANamedAnimation.h"
#include "game/AVisComponent.h"

class AVisFoodData;

// Sells food (SimJP.exe). The player chooses what, and for whom it is made.
class AVisFoodComponent : public AVisComponent
{
public:
	AVisFoodComponent();
	~AVisFoodComponent() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Initialise(AUnit& owner, const PProperties* properties) override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	float GetPathExitDelay(const AUnit& unit, int path) override; // also starts to serve
	void UnitExitedPath(AUnit& unit, int path) override;
	void AffectTemptation(AVisitorTemptation& temptation) override;
	AAccessorTable* GetAccessorTable() override;
	AVisitorInterface::VisitorDrive GetPrimaryVisitorDrive() const override;
	float GetServiceQuality() const override;

	const AVisFoodData* GetFoodData() const;
	AVisFoodData* GetFoodData();
	float GetCurrentFoodQuality() const;
	int GetCurrentFoodCost() const;
	float GetCurrentFoodDelay() const;
	const Toshi::TLString& GetCurrentFoodName() const;
	int GetCurrentFoodType() const;

	// For the accessors.
	void GetFoodTypeScreenName(PPropertyValue& value);
	void CanModifyFoodType(bool& canDecrease, bool& canIncrease);
	void ModifyFoodType(const PPropertyValue& value); // the previous or the next
	void GetMainChoiceIndex(PPropertyValue& value);
	void UpdateFoodType(); // its cost
	void GetBonusTypeScreenName(PPropertyValue& value);
	void CanModifyBonusType(bool& canDecrease, bool& canIncrease);
	void ModifyBonusType(const PPropertyValue& value); // the previous or the next
	void GetBonusChoiceIndex(PPropertyValue& value);

protected:
	static AAccessorTable* TSTDCALL StaticGetAccessorTable();
	const Toshi::TClass* GetStaticDataClass() override;

	static bool sm_bInitialisedBonusNames;
	static const ANamedAnimation sm_oVisitorServeAnim;
	static Toshi::TLString sm_aBonusNames[4];
	static AAccessorTable sm_oAccessorTable;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	int m_iFoodType;
	int m_iBonusType; // AVisitorTypeInfo::VisitorExperienceType
};

JPOG_ASSERT_SIZE(AVisFoodComponent, 0x2C);
