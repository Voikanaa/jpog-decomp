#pragma once

#include "toshi/kernel/math/TVector3.h"

class AActiveUnit;
class APerception;
class AUnit;

namespace jpog
{

// What the drives ask a dinosaur or a person (AActiveUnit), until that class is reimplemented. The functions are named
// after those of AUnit, AUnitDinosaur, AFlock and AUnitTerritory that they stand for.
class ActiveUnitInfo
{
public:
	struct Flock
	{
		float radius;
		Toshi::TVector3 centreMass;
		bool needsFood;           // GetFlockNeed(1)
		unsigned char alphaDrive; // GetCurrentDrive of the unit that leads
	};

	virtual ~ActiveUnitInfo() = default;

	virtual const AUnit& GetUnit() const = 0;
	virtual Toshi::TVector3 GetPosition() const = 0;
	virtual APerception* GetPerception() const = 0; // can be null
	virtual float GetVar(unsigned int index) const = 0;
	virtual float GetTrait(unsigned int index) const = 0;

	virtual bool IsDinosaur() const = 0;
	virtual bool IsHuman() const = 0;
	virtual bool IsFood() const = 0; // AUnitFood: the animals that dinosaurs are fed with
	virtual bool IsCarnivore() const = 0;

	virtual bool IsUnitDead() const = 0;
	virtual bool IsSick() const = 0;
	virtual bool IsHurt() const = 0;
	virtual bool IsEnraged() const = 0;
	virtual bool IsStressed() const = 0;     // our name: a flag that makes the stress drive the strongest
	virtual bool IsUpdatedOften() const = 0; // our name: a flag of its model
	virtual bool HasSteerEffectInternal() const = 0;
	virtual bool IsMachineLocked() const = 0;
	virtual bool HasMusterTarget() const = 0;
	virtual bool IsCommandListEmpty() const = 0;

	virtual bool GetFlock(Flock& flock) const = 0; // false without a flock or without a leader
	virtual bool WantFlockImpulse() const = 0;
	virtual bool IsFlockAlpha() const = 0;
	virtual bool IsGroupHunt() const = 0;

	virtual bool IsTerritorial() const = 0;
	virtual bool IsTerritorialDefense() const = 0;
	virtual bool IsTerritorialLocked() const = 0;
	virtual bool IsTerritoryAllowed() const = 0;
	virtual bool IsTerritoryScriptRunning() const = 0;
	virtual bool IsDefendTerritory() const = 0;
	virtual bool IsTerritoryUpdateNeeded() const = 0;
	virtual void SetTerritoryUpdateNeeded(bool isNeeded) const = 0;
	virtual bool HasTerritory() const = 0;
	virtual bool IsUpdateNeededByTerritory() const = 0; // AUnitTerritory::IsTerritoryUpdateNeeded
	virtual Toshi::TVector3 GetTerritoryCentre() const = 0;
};

// Each program defines these.
const ActiveUnitInfo& GetActiveUnitInfo(const AActiveUnit& unit);
const ActiveUnitInfo* FindDinosaur(unsigned int id); // null if there is none with this id
bool IsVehicle(const AUnit& unit);

} // namespace jpog
