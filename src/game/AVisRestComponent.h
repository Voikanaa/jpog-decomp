#pragma once

#include "game/AVisComponent.h"

// Where visitors rest, such as a bench (SimJP.exe). They stay until they are fit again.
class AVisRestComponent : public AVisComponent
{
public:
	AVisRestComponent();
	~AVisRestComponent() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool IsPathExitUnlocked(const AUnit& unit, int path) override;
	void AffectTemptation(AVisitorTemptation& temptation) override;
	AVisitorInterface::VisitorDrive GetPrimaryVisitorDrive() const override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(AVisRestComponent, 0x24);
