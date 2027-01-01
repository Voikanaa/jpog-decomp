#pragma once

#include "game/AUnitBuilding.h"
#include "game/AUnitProxy.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/strings/TCString.h"

// Hatches dinosaurs with its AHatcheryComponent (Units.dll). Next to it is the box with its power.
class AUnitHatchery : public AUnitBuilding
{
public:
	AUnitHatchery();
	~AUnitHatchery() override;

	JPOG_DECLARE_GAME_CLASS()

public:
	bool IsSerialiseable() override;
	bool Serialise(ASaveData& data) override;
	bool Deserialise(ASaveData& data) override;
	bool OnCreate() override;
	void OnPostCreate() override;
	void OnDestroy() override;

protected:
	void CreatePowerBoxUnit();

private:
	void InitUIFlags(bool isSet); // does nothing

	static const Toshi::TCString ms_coPowerBoxLocatorName;
	static const Toshi::TCString ms_coPowerBoxUnitName;

	Toshi::TManagedPtr<AUnitProxy> m_pPowerBox; // our name
};

JPOG_ASSERT_SIZE(AUnitHatchery, 0x11C);

// When it is destroyed, the hatchery stops.
class AUnitHatcheryPowerBox : public AUnitBuilding
{
public:
	AUnitHatcheryPowerBox();
	~AUnitHatcheryPowerBox() override;

	JPOG_DECLARE_GAME_CLASS()

protected:
	bool IsSerialiseable() override;
	void HurtUnit(float amount, UnitHurtType type, AUnit* attacker) override; // only by bullets
};

JPOG_ASSERT_SIZE(AUnitHatcheryPowerBox, 0x118);
