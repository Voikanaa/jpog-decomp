#pragma once

// The units of Units.dll that are neither dinosaurs nor buildings and that it doesn't export: what lies around in the
// park, parts of other units, and the visitors.

#include "game/AActiveUnit.h"
#include "game/AUnitArtifact.h"
#include "game/AUnitFood.h"
#include "game/AUnitHelicopter.h"
#include "game/AVisibleUnit.h"
#include "game/AVisitorInterface.h"
#include "game/DeclareClass.h"

namespace jpog
{

// What the lures have in common; not a class of the original. They last 150 seconds and give off gas once they lie
// still.
class GasLure : public AUnitArtifact
{
protected:
	void Imp_UpdateAesthetics(float time) override;

private:
	float m_fAge = 0.0f;
	bool m_bHasGas = false;
};

class AUnitCarnLure : public GasLure
{
	JPOG_DECLARE_GAME_CLASS()

public:
	bool IsCarnivoreLure() override { return true; }
};

class AUnitHerbLure : public GasLure
{
	JPOG_DECLARE_GAME_CLASS()

public:
	bool IsHerbivoreLure() override { return true; }
};

// The camera on an AUnitSecurityCamera.
class AUnitCamera : public AVisibleUnit
{
	JPOG_DECLARE_GAME_CLASS()
};

// The gun on an AUnitTurret.
class AUnitTurretGun : public AVisibleUnit
{
	JPOG_DECLARE_GAME_CLASS()
};

class AUnitGunFire : public AVisibleUnit
{
	JPOG_DECLARE_GAME_CLASS()
};

class AUnitMeat : public AVisibleUnit
{
	JPOG_DECLARE_GAME_CLASS()
};

// Of a jeep.
class AUnitWheel : public AVisibleUnit
{
	JPOG_DECLARE_GAME_CLASS()

protected:
	void GetSceneGraphType(bool& hasShadow, int& kind) override;
};

// Quirk `excrement-class`: an active unit, but its TClass says that it is only a visible one.
class AUnitExcrement : public AActiveUnit
{
	JPOG_DECLARE_GAME_CLASS()

protected:
	bool OnCreate() override;
	void OnDestroy() override;
	void Imp_UpdateControl(float time) override; // shrinks when its time is over, which is its health
};

// There are at most 25.
class AUnitFoodBale : public AUnitFood
{
public:
	AUnitFoodBale();
	~AUnitFoodBale() override;

	JPOG_DECLARE_GAME_CLASS()

public:
	void UnitHasExitedBuilding(AUnit& building, LeaveBuildingReason reason) override;
	bool CanBeSquashed() override { return false; }

protected:
	void Imp_UpdateControl(float time) override;

private:
	static int ms_iCount;
};

// A cow or a goat. Above 15 the oldest ones die, above 20 they disappear.
class AUnitFoodCow : public AUnitFood
{
public:
	AUnitFoodCow();
	~AUnitFoodCow() override;

	JPOG_DECLARE_GAME_CLASS()

public:
	void HurtUnit(float amount, UnitHurtType type, AUnit* attacker) override;
	AParam CanGetUp(const AParams& params) override;

protected:
	bool OnCreate() override;
	void OnLoadBehaviour() override;
	void SetAnimBreakpoints() override;
	void Imp_UpdateControl(float time) override;

private:
	static int ms_iCount;
};

class AUnitVisitor : public AVisitorInterface
{
	JPOG_DECLARE_GAME_CLASS()

public:
	AUnitOrders* GetOrders() override;

private:
	static AUnitOrders* ms_poOrders;
};

// Brings visitors to a helipad (AHelipadEntranceComponent).
class AUnitVisitorHelicopter : public AUnitHelicopter
{
	JPOG_DECLARE_GAME_CLASS()

public:
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	void CmdIncomingVisitors() override;

protected:
	void Imp_UpdateControl(float time) override;
	Toshi::TClass& GetSteerClass() const override;
	void OrdersBroken() override;

private:
	enum State : int // our names
	{
		STATE_ARRIVING,
		STATE_WAITING,
		STATE_LEAVING
	};

	void SetState(State state);

	Toshi::TVector3 m_vStart = Toshi::TVector3::VEC_ZERO;
	State m_eState = STATE_ARRIVING;
	float m_fTimer = 0.0f;
};

} // namespace jpog
