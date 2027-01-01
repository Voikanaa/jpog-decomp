#pragma once

#include "game/ASmokeParticles.h"

#include <vector>

// Mist that comes up at a place and drifts away over the ground with the wind, for two minutes (SimJP.exe; only the
// name is exported).
class AMistParticles : public ASmokeParticles
{
public:
	AMistParticles();

	void Initialize() override;
	void SetNumParticles(unsigned int count) override;
	bool IsVisible() override;
	bool Update(float deltaTime) override;

	void SetMistColour(float red, float green, float blue);

private:
	void Start(unsigned int index);
	// Moves with its own speed, and by the wind's step.
	void Move(Particle& particle, float deltaTime, const Toshi::TVector3& step) const;
	float GetAlpha(float life) const;

	std::vector<bool> m_abHasStarted;
	float m_fRed = 1.0f;
	float m_fGreen = 1.0f;
	float m_fBlue = 1.0f;
	float m_fAlpha = 0.8f;
	Toshi::TVector3 m_vDirection;
	int m_iNumAlive = 0; // also those that haven't started
	float m_fTime = 0.0f;
	unsigned int m_uiNumStarted = 0;
};
