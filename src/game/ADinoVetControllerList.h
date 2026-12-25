#pragma once

#include "game/AActualStaffControllerList.h"

// The vets and the dinosaurs that need them (SimJP.exe).
class ADinoVetControllerList : public AActualStaffControllerList
{
public:
	ADinoVetControllerList();
	~ADinoVetControllerList() override;

	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

protected:
	int CalculateBasePriority(const AServiceTarget* target) const override;
	int CalculateBasePriority(const AUnit* unit, AServiceTarget::TargetType type) const override;
	float CalculatePriorityModifier(AActualStaffController* controller, AUnit* unit) const override;
	bool AssignStaffTask(AUnit& staff, AServiceTarget* target) override;
	AUnit* CreateNewStaffAux(AActualStaffController* controller) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();
};

JPOG_ASSERT_SIZE(ADinoVetControllerList, 0x28);
