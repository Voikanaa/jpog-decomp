#pragma once

#include "game/AAccessor.h"
#include "game/AUnitComponent.h"
#include "game/AVisitorInterface.h"

class ACommonBuildingComponent;
class AEnclosureAnalyser;
class AHQualities;
class AUnitBuilding;
class AVisData;

// What visitors can do in a building (SimJP.exe), for a fee.
class AVisComponent : public AUnitComponent
{
public:
	AVisComponent();
	~AVisComponent() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Initialise(AUnit& owner, const PProperties* properties) override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	int GetPopulation() const override;
	int GetCapacity() const override;
	AAccessorTable* GetAccessorTable() override;

	virtual bool DoesSatisfyPrimaryDrive() const; // true
	virtual float GetVisitorNeedManual() const;   // 0
	virtual AVisitorInterface::VisitorDrive GetPrimaryVisitorDrive() const = 0;
	virtual int GetBaseExpectedFee() const; // for a building that is perfect
	virtual float GetServiceQuality() const;
	virtual const AHQualities* GetDinoHabitatQualities() const; // null if it has no view of dinosaurs
	virtual bool DoAcceptVisitor(AVisitorInterface& visitor);   // true
	virtual int GetNumAttractionTypes() const;                  // 1
	virtual AVisitorInterface::VisitorAttractionTypes GetVisitorAttractionType(int index);
	virtual AEnclosureAnalyser* GetEnclosureAnalyser(); // null

	ACommonBuildingComponent* GetCommonBuildingComponent();
	const AVisData* GetVisData() const;
	AVisData* GetVisData();
	int GetVisitorFee() const;
	int GetAttractionNameIndex(); // see AVisData::GetAttractionName; -1 if it has none

	// For the accessors.
	void GetVisitorPopulation(PPropertyValue& value);
	void GetVisitorCapacity(PPropertyValue& value);
	void GetPerUseFee(PPropertyValue& value);
	void CanModifyPerUseFee(bool& canDecrease, bool& canIncrease);
	void ModifyPerUseFee(const PPropertyValue& value); // one step, down if the value is negative
	void GetPerUseCost(PPropertyValue& value);
	void GetAttractionName(PPropertyValue& value);
	void CanModifyAttractionName(bool& canDecrease, bool& canIncrease);
	void ModifyAttractionName(const PPropertyValue& value); // the previous or the next
	void EnterCamera(const PPropertyValue& value);          // the view from the building

protected:
	static AAccessorTable* TSTDCALL StaticGetAccessorTable();
	const Toshi::TClass* GetStaticDataClass() override;
	void Imp_UpdateControl(float time) override;

	AUnitBuilding* GetOwnerBuilding() const;
	void ChargeFee(AVisitorInterface& visitor); // what the visitor expects to pay
	void AddVisitorDirtiness();
	float CalculateTemptationValue() const; // from 0.5 (expensive) to 1

	static AAccessorTable sm_oAccessorTable;

	int m_iVisitorCapacity;
	int m_iPopulation;
	int m_iVisitorCost;
	int m_iVisitorFee;
	int m_iAttractionName;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(AVisComponent, 0x24);
