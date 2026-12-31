#pragma once

#include "game/AVisComponent.h"

// A building where safaris start (SimJP.exe). Not written yet: only what finished code uses.
class AVisSafariComponent : public AVisComponent
{
public:
	enum SafariState : int // our names
	{
		SAFARI_AT_DEPOT = 0,
		SAFARI_DESTROYED = 6
	};

	Toshi::TClass& GetClass() const override;
	static Toshi::TClass m_sClass;

	SafariState GetState() const;
	void SpawnDeadJeepInFrontOfDepot(float angle); // a new car; the angle to the building's front
	void SwitchOffUserControlledState();           // the player no longer drives its car
	Toshi::TManagedPtr<AUnitProxy> GetSafariJeep();
	void SetGarageDoorState(bool isOpen);
};
