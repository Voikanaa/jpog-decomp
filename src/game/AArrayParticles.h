#pragma once

#include "game/AParticles.h"

#include <vector>

// An effect of up to 320 pictures that face the camera and each have a life, from 1 to 0 (SimJP.exe; not exported, our
// name). The original gets their memory in blocks of 32 from a pool that all effects share, and has fewer when it is
// empty; here each effect has its own.
class AArrayParticles : public AParticles
{
public:
	AArrayParticles();

	void Initialize() override {}
	void Deinitialize() override;
	void SetNumParticles(unsigned int count) override; // the number stays the same if there are too many
	void SetSize(float start, float end) override;
	void Render() override;

	void SetLifeLostPerSecond(float life) { m_fLifeLostPerSecond = life; }
	float GetLifeLostPerSecond() const { return m_fLifeLostPerSecond; }

protected:
	struct Particle
	{
		Toshi::TVector3 vPosition;
		Toshi::TVector3 vVelocity;
		float fLife = 0.0f;
		float fTurn = 0.0f; // of smoke
		unsigned int uiColour = 0;
	};

	bool IsAnyVisible(float radius) const;                                // a ball around each one
	virtual void FillVertices(const Particle& particle, Vertex* corners); // see SetCorners

	std::vector<Particle> m_aParticles; // more than there are shown
	float m_fLifeLostPerSecond;
	float m_fEndSize;
	float m_fStartSize;

private:
	static Frames GetFrame(int kind, float life, int& frame);
};
