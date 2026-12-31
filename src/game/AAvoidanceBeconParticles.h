#pragma once

#include "game/AArrayParticles.h"

// Rings that grow on the ground around an avoidance beacon, or once on the water (SimJP.exe; only the name is exported,
// spelled like this).
class AAvoidanceBeconParticles : public AArrayParticles
{
public:
	AAvoidanceBeconParticles();

	void Initialize() override;
	void Deinitialize() override;
	unsigned int GetVertsPerNumParticles(unsigned int count) override;
	unsigned int GetMinNumParticles() override;
	bool IsVisible() override;
	bool Update(float deltaTime) override;
	void Render() override;

	// Our names.
	void StartPulsing();
	void StopPulsing(); // when the rings that are there have ended
	void StopNow();
	void SetSplash(bool isSplash) { m_bIsSplash = isSplash; } // white, and ends by itself
	bool IsPulsing() const { return (m_uiFlags & FLAG_ACTIVE) != 0; }

private:
	enum Flags : unsigned char // our names
	{
		FLAG_LAST = 1, // no ring starts again
		FLAG_ACTIVE = 2,
		FLAG_END = 4 // all rings end now
	};

	float GetRingAlpha(float life) const;

	unsigned char m_uiFlags;
	bool m_bIsSplash;
	float m_fSoundPause; // until the next sound can start
	float m_fTime;       // since the start
};
