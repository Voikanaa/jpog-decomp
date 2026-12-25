#pragma once

#include "game/ANamedAnimation.h"
#include "game/AVisComponent.h"

class AVisFoodData;

// Sells souvenirs (SimJP.exe), and umbrellas after an upgrade.
class AVisShopComponent : public AVisComponent
{
public:
	AVisShopComponent();
	~AVisShopComponent() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Initialise(AUnit& owner, const PProperties* properties) override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	float GetPathExitDelay(const AUnit& unit, int path) override; // also starts to serve
	void UnitExitedPath(AUnit& unit, int path) override;
	void AffectTemptation(AVisitorTemptation& temptation) override;
	AAccessorTable* GetAccessorTable() override;
	AVisitorInterface::VisitorDrive GetPrimaryVisitorDrive() const override; // not a drive: an attraction
	float GetServiceQuality() const override;
	int GetNumAttractionTypes() const override;
	AVisitorInterface::VisitorAttractionTypes GetVisitorAttractionType(int index) override;

	// For the accessors.
	void GetSouvenirTypeScreenName(PPropertyValue& value);
	void CanModifySouvenirType(bool& canDecrease, bool& canIncrease);
	void ModifySouvenirType(const PPropertyValue& value); // the previous or the next
	void GetMainChoiceIndex(PPropertyValue& value);
	void GetBonusTypeScreenName(PPropertyValue& value);
	void CanModifyBonusType(bool& canDecrease, bool& canIncrease);
	void ModifyBonusType(const PPropertyValue& value); // the previous or the next
	void GetBonusChoiceIndex(PPropertyValue& value);
	void SetUpgradeUmbrellas(const PPropertyValue& value);

protected:
	static AAccessorTable* TSTDCALL StaticGetAccessorTable();
	const Toshi::TClass* GetStaticDataClass() override;
	AVisFoodData* GetFoodData(); // what it sells

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static bool sm_bInitialisedBonusNames;
	static const ANamedAnimation sm_oVisitorServeAnim;
	static Toshi::TLString sm_aBonusNames[4];
	static AAccessorTable sm_oAccessorTable;

	int m_iSouvenirType;
	int m_iBonusType; // AVisitorTypeInfo::VisitorExperienceType
	bool m_bHasUmbrellas;
};

JPOG_ASSERT_SIZE(AVisShopComponent, 0x30);
