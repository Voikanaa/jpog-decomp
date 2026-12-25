#pragma once

#include "game/AUnitBuilding.h"

// A building that stands on the road, such as a gate (SimJP.exe).
class AUnitRoadBuilding : public AUnitBuilding
{
public:
	AUnitRoadBuilding();
	~AUnitRoadBuilding() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	AKinematicsObstructionArray* GetKinematicsObstructionArray() override;

protected:
	void InitialiseUnitSpecific() override;
	void DenitialiseUnitSpecific() override;
	void PostBuildingClearRegion(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom) override;
	void PlaceFootPrintUIFlags(bool isPlaced, FacingDirection facing) override;

private:
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	AKinematicsObstructionArray* m_pObstructions; // or null
	float m_fAestheticBoost;                      // not used, like the next two
	unsigned int m_uiUnused;
	bool m_bUnused;
};

JPOG_ASSERT_SIZE(AUnitRoadBuilding, 0x128);
