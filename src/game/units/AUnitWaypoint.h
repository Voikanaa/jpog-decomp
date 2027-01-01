#pragma once

#include "game/AUnitStaff.h"
#include "game/DeclareClass.h"

// Marks a place where the player sends units (Units.dll). It turns with the clouds.
class AUnitWaypoint : public AUnitStaff
{
public:
	AUnitWaypoint();
	~AUnitWaypoint() override;

	JPOG_DECLARE_GAME_CLASS()

public:
	bool IsSerialiseable() override;
	bool OnCreate() override;
	void Imp_UpdateControl(float time) override;
	void Imp_UpdateAesthetics(float time) override;
};

JPOG_ASSERT_SIZE(AUnitWaypoint, 0x80);
