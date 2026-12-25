#pragma once

#include "common/abi.h"
#include "toshi/kernel/TObject.h"

namespace Toshi
{
class TCString;
class TVector3;
} // namespace Toshi

class ASaveData;
class AUnit;

// Where a dinosaur lives (SimJP.exe). Not written yet: only what finished code uses.
class AUnitTerritory : public Toshi::TObject
{
public:
	enum TERRITORY_FACTORS : int // our names, after AUnitTerritory::m_szFactorNames
	{
		TERRITORY_WATER,
		TERRITORY_FOOD,
		TERRITORY_SOCIAL,
		TERRITORY_GROUND
	};

	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);
	bool AddTerritoryFactor(TERRITORY_FACTORS type, const Toshi::TVector3& position, float weight, const AUnit& owner);
	// By the name of the type. The place can be null if there is a unit.
	bool AddTerritoryFactor(const Toshi::TCString& type, const Toshi::TVector3* position, const AUnit* unit,
	                        const AUnit& owner);
	void UpdateTerritory();
	JPOG_CONST_RESULT float GetTerritoryRadiusSq();
	JPOG_CONST_RESULT float GetTerritoryRadius();
	const Toshi::TVector3& GetTerritoryCentre();
	int GetNumFactors();
	void EnableDecal(bool isEnabled); // its border on the ground
};
