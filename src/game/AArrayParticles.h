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

	static unsigned int GetColour(float red, float green, float blue, float alpha); // 1 is full

protected:
	using Vertex = AParticleSystem::Vertex;

	// How many pictures are in the texture. An effect shows them one after the other during the life of a particle.
	enum Frames : int // our names
	{
		FRAMES_1,
		FRAMES_3, // above each other, from the bottom
		FRAMES_4,
		FRAMES_16,
		FRAMES_49 // the first 11
	};

	struct Particle
	{
		Toshi::TVector3 vPosition;
		Toshi::TVector3 vVelocity;
		float fLife = 0.0f;
		float fTurn = 0.0f; // of smoke
		unsigned int uiColour = 0;
	};

	virtual void FillVertices(const Particle& particle, Vertex* corners); // see SetCorners
	// Sets the corners of a picture: the left ones first, each from the top.
	static void SetTexture(Vertex* corners, Frames frames, int frame);
	static void SetCorners(Vertex* corners, const Toshi::TVector3& position, float size);
	static void SetColour(Vertex* corners, unsigned int colour);

	std::vector<Particle> m_aParticles; // more than there are shown
	float m_fLifeLostPerSecond;
	float m_fEndSize;
	float m_fStartSize;

private:
	static Frames GetFrame(int kind, float life, int& frame);
};
