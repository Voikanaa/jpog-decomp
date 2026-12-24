#pragma once

#include "common/layout.h"

// How a unit moves (SimJP.exe). AUnitFactory reads the values from the unit's traits.
class ASteerTraits
{
public:
	ASteerTraits();
	ASteerTraits(const ASteerTraits& other) = default;
	ASteerTraits& operator=(const ASteerTraits& other);
	virtual ~ASteerTraits();

	// Our names, after the traits.
	float m_fRadius;
	float m_fHalfRadius;
	float m_fMass;
	float m_fMaxTurnRate; // NHRate
	float m_fGoalToleranceSquared;
	float m_fArrival;
	float m_fMaxForce;
	float m_fMaxSpeed;     // Speed
	float m_fAcceleration; // the original leaves this and the next one unset
	float m_fDeceleration;

private:
	void Init(); // all zero
};

JPOG_ASSERT_SIZE(ASteerTraits, 0x2C);
