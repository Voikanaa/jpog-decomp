#pragma once

#include "game/AInteriorPath.h"

class AUnitComponent;

// A path that belongs to a component of the building (SimJP.exe).
class AInteriorSpecialPath : public AInteriorPath
{
public:
	AInteriorSpecialPath();
	~AInteriorSpecialPath() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Create(AUnitBuilding& building, AInteriorPathData* data) override;

protected:
	// The component decides; without one these do the same as for other paths.
	bool IsPathAllowed(AUnit& unit, AUserData& user) override;
	bool IsPathEntryUnlocked(AUnit& unit, AUserData& user) override;
	bool IsPathExitUnlocked(AUnit& unit, AUserData& user) override; // not before the delay is over
	void UnitEnteredPath(AUnit& unit, AUserData& user) override;
	void UnitExitedPath(AUnit& unit, AUserData& user) override;
	void UnitEnqueue(AUnit& unit, AUserData& user) override;
	void UnitDequeue(AUnit& unit, AUserData& user) override;

	AUnitComponent* GetComponent(); // null if it has none

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	Toshi::TManagedPtr<AUnitProxy> m_pBuilding;
	float m_fExitTime = -1.0f; // when the unit at the end may leave; negative if none waits
};

JPOG_ASSERT_SIZE(AInteriorSpecialPath, 0x20);
