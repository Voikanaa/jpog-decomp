#pragma once

#include "common/layout.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TVector3.h"

namespace Toshi
{
class TCString;
class TTerrainDecal;
} // namespace Toshi

class ASaveData;
class AUnit;

// A mark on the ground that shows where a territory is.
struct ATerritoryDecal : public Toshi::TNodeList<ATerritoryDecal>::TNode
{
	ATerritoryDecal() = default;
	ATerritoryDecal(const ATerritoryDecal&) = delete;
	ATerritoryDecal& operator=(const ATerritoryDecal&) = delete;
	virtual ~ATerritoryDecal(); // also removes the decal

	Toshi::TTerrainDecal* m_pDecal = nullptr;
};

// Where a dinosaur lives (SimJP.exe): a circle around the places that it likes, at most one of each type.
class AUnitTerritory : public Toshi::TObject
{
	JPOG_DECLARE_GAME_CLASS()

public:
	enum TERRITORY_FACTORS : int // our names, after m_szFactorNames
	{
		TERRITORY_WATER,
		TERRITORY_FOOD,
		TERRITORY_SOCIAL,
		TERRITORY_GROUND
	};

	AUnitTerritory();
	AUnitTerritory(const AUnitTerritory&) = delete;
	AUnitTerritory& operator=(const AUnitTerritory&) = delete;
	~AUnitTerritory() override;

	Toshi::TNodeList<ATerritoryDecal>& GetDecalsList();
	bool PointInsideTerritory(const Toshi::TVector3& position);
	float GetTerritoryRating(const Toshi::TVector3& position); // 1 in the centre, 0 outside
	// Adds a place that `owner` likes, or moves the one of this type if the new one is better.
	bool AddTerritoryFactor(TERRITORY_FACTORS type, const Toshi::TVector3& position, float radius, const AUnit& owner);
	bool AddTerritoryFactor(const Toshi::TCString& type, const Toshi::TVector3* position, const AUnit* unit,
	                        const AUnit& owner); // does nothing
	bool IsTerritoryUpdateNeeded();              // if the centre has moved far since UpdateTerritory
	void UpdateTerritory();
	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);
	void EnableDecal(bool isEnabled); // whether UpdateTerritory shows it on the ground
	JPOG_CONST_RESULT float GetTerritoryRadiusSq();
	JPOG_CONST_RESULT float GetTerritoryRadius();
	const Toshi::TVector3& GetTerritoryCentre();
	int GetNumFactors();

private:
	struct ATerritoryFactor : public Toshi::TNodeList<ATerritoryFactor>::TNode
	{
		TERRITORY_FACTORS m_eType;
		Toshi::TVector3 m_vPosition;
		float m_fRadius;
		float m_fRating;
	};

	void InsertFactorSorted(ATerritoryFactor* factor); // the best first
	ATerritoryFactor* GetTerritoryFactor(TERRITORY_FACTORS type);
	void AdjustTerritoryZone(float radius);
	float CalcTerritoryFactorRating(TERRITORY_FACTORS type, const Toshi::TVector3& position, float radius,
	                                const AUnit& owner);
	float TerritoryFactorRatingWater(const Toshi::TVector3& position, float radius, const AUnit& owner);
	float TerritoryFactorRatingGround(const Toshi::TVector3& position, float radius, const AUnit& owner);
	float TerritoryFactorRatingSocial(const Toshi::TVector3& position, float radius, const AUnit& owner);
	float TerritoryFactorRatingFood(const Toshi::TVector3& position, float radius, const AUnit& owner);
	void UpdateDecal();
	bool IsValidPosition(const Toshi::TVector3& position);

	static const char** m_szFactorNames;

	Toshi::TNodeList<ATerritoryFactor> m_oFactors;
	Toshi::TNodeList<ATerritoryFactor>::TNode m_oUnused;
	Toshi::TVector3 m_vCentre;
	float m_fRadius;
	float m_fRadiusSq;
	float m_fInverseRadiusSq;
	float m_fRating;
	Toshi::TVector3 m_vLastCentre; // at the last UpdateTerritory
	Toshi::TNodeList<ATerritoryDecal> m_oDecals;
	unsigned char m_uiFlags;
};

JPOG_ASSERT_SIZE(AUnitTerritory, 0x5C);
