#pragma once

#include "game/AArrayParticles.h"
#include "toshi/kernel/math/TVector4.h"

// Clouds in a ring around the camera, which slowly turn (SimJP.exe; only the name is exported). ASky has none.
class ACloudParticles : public AArrayParticles
{
public:
	ACloudParticles();

	void Initialize() override;
	void Deinitialize() override;
	unsigned int GetMinNumParticles() override;
	void SetNumParticles(unsigned int count) override; // also places new ones
	bool IsVisible() override;
	bool IsBeforeScene() override;
	bool Update(float deltaTime) override;
	void Render() override;

	void SetRadius(float radius) { m_fRadius = radius; }
	void SetHeight(float height) { m_fHeight = height; }
	// Changes to another number, colour and sizes. Our name.
	void Change(unsigned int count, const Toshi::TVector4& colour, float startSize, float endSize, float time);

private:
	struct Look
	{
		unsigned int uiCount = 100;
		Toshi::TVector4 vColour = {1.0f, 1.0f, 1.0f, 0.5f};
		float fStartSize = 0.5f;
		float fEndSize = 1.3f;
	};

	void Place(unsigned int first, unsigned int end);
	void UpdateChange(float deltaTime);
	// Places it at its angle, which is its turn. Its life is how far it is inside the ring.
	Toshi::TVector3 GetPlace(const Particle& particle, const Toshi::TVector3& centre) const;

	float m_fRadius = 30.0f;
	float m_fHeight = -10.0f;
	float m_fTime = 0.0f; // of the change
	float m_fChangeTime = 0.0f;
	unsigned int m_uiColour;
	bool m_bIsChanging = false;
	Look m_oOld;
	Look m_oNew;
};
