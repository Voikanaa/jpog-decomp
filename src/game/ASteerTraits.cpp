#include "game/ASteerTraits.h"

ASteerTraits::ASteerTraits()
{
	Init();
}

ASteerTraits& ASteerTraits::operator=(const ASteerTraits& other) = default;
ASteerTraits::~ASteerTraits() = default;

void ASteerTraits::Init()
{
	m_fRadius = 0.0f;
	m_fHalfRadius = 0.0f;
	m_fMass = 0.0f;
	m_fMaxTurnRate = 0.0f;
	m_fGoalToleranceSquared = 0.0f;
	m_fArrival = 0.0f;
	m_fMaxForce = 0.0f;
	m_fMaxSpeed = 0.0f;
	m_fAcceleration = 0.0f;
	m_fDeceleration = 0.0f;
}
