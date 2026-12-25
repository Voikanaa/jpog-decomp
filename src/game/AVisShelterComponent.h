#pragma once

#include "game/AVisComponent.h"

// Where visitors are safe from dinosaurs and storms (SimJP.exe). They stay until they feel safe.
class AVisShelterComponent : public AVisComponent
{
public:
	AVisShelterComponent();
	~AVisShelterComponent() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool IsPathExitUnlocked(const AUnit& unit, int path) override;
	float GetPathExitDelay(const AUnit& unit, int path) override;
	void UnitExitedPath(AUnit& unit, int path) override;
	void AffectTemptation(AVisitorTemptation& temptation) override;
	void VisitorAtBuildingEffect(AVisitorInterface* visitor) override; // none
	AVisitorInterface::VisitorDrive GetPrimaryVisitorDrive() const override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(AVisShelterComponent, 0x24);
