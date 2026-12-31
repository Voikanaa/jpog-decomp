#pragma once

#include "game/AAttachedTransform.h"
#include "game/AInteriorPathData.h"

// A path that belongs to a component of the building (SimJP.exe), which decides who may walk on it and when.
class AInteriorSpecialPathData : public AInteriorPathData
{
public:
	AInteriorSpecialPathData();
	~AInteriorSpecialPathData() override;

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	void Create(AUnitBuilding& building, const PProperties* properties, int network,
	            AInteriorNetworkNames::NetworkTypes type, int path, int numPaths) override;
	const Toshi::TClass& GetPathClass() override;

private:
	friend class AInteriorSpecialPath;
	friend class AInteriorAnimatingPath;

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	int m_iComponent = -1;
	int m_iCode = -1;                // what the component calls the path
	float m_fWaitPeriod = 0.0f;      // seconds before a unit may leave
	AAttachedTransform m_oTransform; // of units on the path
};

JPOG_ASSERT_SIZE(AInteriorSpecialPathData, 0x48);
