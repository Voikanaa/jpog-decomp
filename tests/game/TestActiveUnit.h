#pragma once

#include "game/AActiveUnit.h"
#include "game/APerception.h"
#include "game/ActiveUnitInfo.h"
#include "game/TestUnit.h"

// A dinosaur or a person for which jpog::GetActiveUnitInfo gives `info`.
class ActiveUnitWithInfo : public AActiveUnit
{
public:
	explicit ActiveUnitWithInfo(const jpog::ActiveUnitInfo& info) : m_oInfo(info) {}

	const jpog::ActiveUnitInfo& m_oInfo;
};

// What the drives ask such a unit, until AUnitDinosaur is reimplemented. Tests set the members.
class TestActiveUnit : public jpog::ActiveUnitInfo
{
public:
	TestActiveUnit(AUIDMap& map, unsigned int id) : m_oUnit(map, id), m_oActiveUnit(*this) {}

	operator const AActiveUnit&() const { return m_oActiveUnit; }

	const AUnit& GetUnit() const override { return m_oUnit; }
	TestUnit& GetTestUnit() { return m_oUnit; }
	Toshi::TVector3 GetPosition() const override { return m_vPosition; }
	APerception* GetPerception() const override { return m_pPerception; }
	float GetVar(unsigned int index) const override { return m_afVars[index]; }
	float GetTrait(unsigned int index) const override { return m_afTraits[index]; }
	bool IsCommandListEmpty() const override { return !m_bHasCommand; }
	bool GetFlock(Flock& flock) const override
	{
		flock = m_oFlock;
		return m_bHasFlock;
	}
	bool IsTerritoryUpdateNeeded() const override { return m_bTerritoryUpdateNeeded; }
	void SetTerritoryUpdateNeeded(bool isNeeded) const override { m_bTerritoryUpdateNeeded = isNeeded; }
	Toshi::TVector3 GetTerritoryCentre() const override { return m_vTerritoryCentre; }
	bool IsDinosaur() const override { return m_bDinosaur; }
	bool IsHuman() const override { return m_bHuman; }
	bool IsFood() const override { return m_bFood; }
	bool IsCarnivore() const override { return m_bCarnivore; }
	bool IsUnitDead() const override { return m_bUnitDead; }
	bool IsSick() const override { return m_bSick; }
	bool IsHurt() const override { return m_bHurt; }
	bool IsEnraged() const override { return m_bEnraged; }
	bool IsStressed() const override { return m_bStressed; }
	bool IsUpdatedOften() const override { return m_bUpdatedOften; }
	bool HasSteerEffectInternal() const override { return m_bSteerEffectInternal; }
	bool IsMachineLocked() const override { return m_bMachineLocked; }
	bool HasMusterTarget() const override { return m_bMusterTarget; }
	bool WantFlockImpulse() const override { return m_bWantFlockImpulse; }
	bool IsFlockAlpha() const override { return m_bFlockAlpha; }
	bool IsGroupHunt() const override { return m_bGroupHunt; }
	bool IsTerritorial() const override { return m_bTerritorial; }
	bool IsTerritorialDefense() const override { return m_bTerritorialDefense; }
	bool IsTerritorialLocked() const override { return m_bTerritorialLocked; }
	bool IsTerritoryAllowed() const override { return m_bTerritoryAllowed; }
	bool IsTerritoryScriptRunning() const override { return m_bTerritoryScriptRunning; }
	bool IsDefendTerritory() const override { return m_bDefendTerritory; }
	bool HasTerritory() const override { return m_bTerritory; }
	bool IsUpdateNeededByTerritory() const override { return m_bUpdateNeededByTerritory; }

	TestUnit m_oUnit;
	ActiveUnitWithInfo m_oActiveUnit;
	Toshi::TVector3 m_vPosition = Toshi::TVector3(0.0f, 0.0f, 0.0f);
	Toshi::TVector3 m_vTerritoryCentre = Toshi::TVector3(0.0f, 0.0f, 0.0f);
	APerception* m_pPerception = nullptr;
	float m_afVars[13] = {};
	float m_afTraits[50] = {};
	Flock m_oFlock = {0.0f, Toshi::TVector3(0.0f, 0.0f, 0.0f), false, 0};
	bool m_bHasFlock = false;
	bool m_bHasCommand = false;
	mutable bool m_bTerritoryUpdateNeeded = false;
	bool m_bDinosaur = false;
	bool m_bHuman = false;
	bool m_bFood = false;
	bool m_bCarnivore = false;
	bool m_bUnitDead = false;
	bool m_bSick = false;
	bool m_bHurt = false;
	bool m_bEnraged = false;
	bool m_bStressed = false;
	bool m_bUpdatedOften = false;
	bool m_bSteerEffectInternal = false;
	bool m_bMachineLocked = false;
	bool m_bMusterTarget = false;
	bool m_bWantFlockImpulse = false;
	bool m_bFlockAlpha = false;
	bool m_bGroupHunt = false;
	bool m_bTerritorial = false;
	bool m_bTerritorialDefense = false;
	bool m_bTerritorialLocked = false;
	bool m_bTerritoryAllowed = false;
	bool m_bTerritoryScriptRunning = false;
	bool m_bDefendTerritory = false;
	bool m_bTerritory = false;
	bool m_bUpdateNeededByTerritory = false;
};

namespace jpog::test
{

inline const TestActiveUnit* g_pRival; // what jpog::FindDinosaur finds, by its id

} // namespace jpog::test
