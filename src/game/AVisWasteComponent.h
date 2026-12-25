#pragma once

#include "game/AVisComponent.h"

// A toilet (SimJP.exe).
class AVisWasteComponent : public AVisComponent
{
public:
	AVisWasteComponent();
	~AVisWasteComponent() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	int GetPathCodeForName(const Toshi::TPCString& name) override;
	bool IsPathAllowed(const AUnit& unit, int path) override;
	float GetPathExitDelay(const AUnit& unit, int path) override;
	void UnitExitedPath(AUnit& unit, int path) override;
	void AffectTemptation(AVisitorTemptation& temptation) override;
	AVisitorInterface::VisitorDrive GetPrimaryVisitorDrive() const override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(AVisWasteComponent, 0x24);
