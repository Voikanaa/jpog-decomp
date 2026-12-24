#pragma once

#include "game/ABehavoirSimLOD.h"

// What a dinosaur does with its drive while it is far away, instead of running its state machines (SimJP.exe).
class ADinoBehaviourLOD : public ABehavoirSimLOD
{
public:
	ADinoBehaviourLOD();
	~ADinoBehaviourLOD() override;

	Toshi::TClass& GetClass() const override;

	void UpdateBehaviour(AActiveUnit* unit, ADrivesEnumeration::DRIVES_ENUMERATION drive, float time) override;

	static Toshi::TClass m_sClass;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	void UpdateGeneral(AActiveUnit* unit);
	void UpdateHunger(AActiveUnit* unit);
	void UpdateThirst(AActiveUnit* unit);
	void UpdateSleep(AActiveUnit* unit);
	void UpdateDefecate(AActiveUnit* unit);
	void UpdateExhaustion(AActiveUnit* unit);
	void UpdateFlee(AActiveUnit* unit);
	void SimFight(AActiveUnit* unit);
	void UpdateDirective(AActiveUnit* unit);
	void UpdateMate(AActiveUnit* unit);
	void UpdateTerritory(AActiveUnit* unit);
	void UpdateCommunicate(AActiveUnit* unit);
	void UpdatePlay(AActiveUnit* unit);
	void UpdateDefend(AActiveUnit* unit);

	ADrivesEnumeration::DRIVES_ENUMERATION m_eDrive; // the last one that began something
	float m_fTime;                                   // since the last update
};

JPOG_ASSERT_SIZE(ADinoBehaviourLOD, 0xC);
