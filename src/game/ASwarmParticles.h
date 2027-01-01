#pragma once

#include "game/AArrayParticles.h"

// Insects that fly around a place, as small black pictures (SimJP.exe; only the name is exported). The other effects
// that fly or run are made from it.
class ASwarmParticles : public AArrayParticles
{
public:
	ASwarmParticles();

	void Initialize() override;
	void Deinitialize() override;
	void SetNumParticles(unsigned int count) override; // also places new ones
	bool IsVisible() override;
	bool Update(float deltaTime) override;
	void Render() override;

	void SetHeight(float height, float range);

protected:
	void Place(unsigned int first, unsigned int end); // anywhere around the centre
	// Turns away from the centre's far side: odd ones to the left, others to the right.
	void TurnBack(const Toshi::TVector3& position, Toshi::TVector3& velocity, unsigned int index, float angle) const;
	bool IsFarAway(const Toshi::TVector3& position, float radius) const; // more than 1.5 times that
	bool IsAnyVisible(float radius) const;                               // a ball around each one
	static void Accelerate(Toshi::TVector3& velocity, float factor);     // up to a limit

	float m_fMinSpeed;
	float m_fMaxSpeed;
	float m_fSpeedUp; // parts of the speed for each second
	float m_fSlowDown;
	float m_fTurnSpeed; // half turns for each second
	float m_fHeight;    // where they start, with random values of up to the range
	float m_fHeightRange;
	float m_fVelocityRange;
	float m_fFallRange; // upwards, as the height is negative
	float m_fMinFall;
	float m_fTime;
	float m_fStartRadius;
	float m_fRadius; // they turn back outside of this
	Toshi::TVector3 m_vDirection;
};
