#pragma once

#include "game/AEnclosureAnalyser.h"
#include "game/AVisComponent.h"

#include <memory>

// Where visitors watch dinosaurs (SimJP.exe): the longer the player lets them stay, the better they like it.
class AVisViewingComponent : public AVisComponent
{
public:
	AVisViewingComponent();
	~AVisViewingComponent() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Initialise(AUnit& owner, const PProperties* properties) override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	int GetPathCodeForName(const Toshi::TPCString& name) override;
	float GetPathExitDelay(const AUnit& unit, int path) override;
	void UnitExitedPath(AUnit& unit, int path) override;
	AUserAestheticState GetUserAestheticState(AUnit& unit, int path) override;
	void AffectTemptation(AVisitorTemptation& temptation) override;
	AAccessorTable* GetAccessorTable() override;
	AVisitorInterface::VisitorDrive GetPrimaryVisitorDrive() const override;
	float GetServiceQuality() const override;
	const AHQualities* GetDinoHabitatQualities() const override;
	AEnclosureAnalyser* GetEnclosureAnalyser() override;

	float GetDinoQuality(AQualities::QualityTypes type) const;

	// For the accessors.
	void GetGUIBuildingStatus(PPropertyValue& value); // open, closed or damaged
	void CanModifyBuildingStatus(bool& canDecrease, bool& canIncrease);
	void ModifyBuildingStatus(const PPropertyValue& value); // opens or closes the building
	void SetUpgradeBinoculars(const PPropertyValue& value);
	void GetLastDinoEvent(PPropertyValue& value);
	void GetExperienceScore(PPropertyValue& value); // in percent
	void GetEnvironmentExperience(PPropertyValue& value);
	void GetViolentExperience(PPropertyValue& value);
	void GetNonviolentExperience(PPropertyValue& value);
	void GetDuration(PPropertyValue& value);
	void SetDuration(const PPropertyValue& value);
	void CanModifyDuration(bool& canDecrease, bool& canIncrease);
	void ModifyDuration(const PPropertyValue& value); // one step, down if the value is negative

protected:
	static AAccessorTable* TSTDCALL StaticGetAccessorTable();
	void Imp_UpdateControl(float time) override;

	int FindUserInList(const AUnit& unit) const; // -1 if it isn't there
	void AddUserToList(AUnit& unit);
	void RemoveUserFromList(AUnit& unit);
	void RemoveUserFromList(int index);

	static AAccessorTable sm_oAccessorTable;
	static const int MAX_UNITS;
	static const float DEFAULT_VIEWING_RADIUS;
	static const int sm_aStatusLabels[]; // texts

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	float m_fViewingRadius;          // without binoculars
	float m_fVisitorDuration = 0.5f; // from 0 to 1
	AEnclosureAnalyser m_oAnalyser;
	std::unique_ptr<Toshi::TManagedPtr<AUnitProxy>[]> m_apUsers; // who is watching
	int m_iUserCount = 0;
};

JPOG_ASSERT_SIZE(AVisViewingComponent, 0xC4);
