#pragma once

#include "game/AArrayParticles.h"

#include <vector>

// Clouds of a row of puffs each, which drift with the wind over a place, or high around the camera (SimJP.exe; only the
// name is exported).
class APuffCloudParticles : public AArrayParticles
{
public:
	APuffCloudParticles();

	void Initialize() override;
	void Deinitialize() override;
	unsigned int GetMinNumParticles() override;
	float GetFadeFactor() override;
	bool IsVisible() override;
	bool Update(float deltaTime) override;
	void Render() override;

	void SetFollowsCamera(bool followsCamera); // also sets the other values

private:
	struct Cloud
	{
		float fAge = 0.0f;
		Toshi::TVector3 vColour;
		float fAlpha = 0.0f;
		unsigned int uiNumPuffs = 0;
	};

	void SetNumPuffs();
	void Restart(Cloud& cloud, unsigned int first); // where the wind comes from
	// From 1 in the middle to 0 at the edge.
	float GetFade(float distanceSquared) const;
	void Move(const Cloud& cloud, unsigned int first, float fade, const Toshi::TVector3& step);
	Toshi::TVector3 GetPuffStep() const; // from one puff of a cloud to the next
	static Toshi::TVector3 GetAnyGrey();

	std::vector<Cloud> m_aClouds;
	unsigned int m_uiNumClouds;
	float m_fInnerRadius;
	float m_fOuterRadius;
	Toshi::TVector3 m_vWind;
	float m_fSpeed;
	float m_fMinAlpha;
	float m_fMaxAlpha;
	float m_fLength;
	bool m_bFollowsCamera;
};
