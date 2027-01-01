#pragma once

#include "game/AParticles.h"
#include "game/AUnitProxy.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/math/TQuaternion.h"

#include <vector>

// The funnel of a tornado, from the ground up, with the debris that flies around it (SimJP.exe; only the name is
// exported). It is made of flat slices, which are seen from above, and of walls between them for the other directions.
// Three rings bend it. The debris can't be seen in the game, as the AParticleSystem makes no models of its kinds.
class ATornadoParticles : public AParticles
{
public:
	void Initialize() override;
	void Deinitialize() override;
	AUnit* GetOwner() override;
	unsigned int GetMinNumParticles() override; // all of them
	void SetNumParticles(unsigned int count) override;
	bool IsVisible() override;
	bool Update(float deltaTime) override;
	void Render() override;

	void SetOwner(AUnit* unit); // it follows the unit

	// Until this is called it can't be seen.
	void FadeIn(float seconds);
	void FadeOut(float seconds); // and ends
	bool HasFadedOut() const { return m_bHasFadedOut; }

private:
	static constexpr int NUM_RINGS = 3;
	static constexpr int NUM_DEBRIS = 20;
	static constexpr int SLICES = 50;

	enum Fade : int
	{
		FADE_IN,
		FADE_OUT,
		FADE_NONE
	};
	struct Slice
	{
		Toshi::TVector3 vPosition;
		float fAngle = 0.0f;
		unsigned int uiColour = 0;
	};
	struct Ring // a place on the way up, which moves in a circle
	{
		float fSwing;
		float fMiddle;
		float fAngle = 0.0f;
		float fRadius = 0.0f; // changes around the middle
		float fX = 0.0f;
		float fZ = 0.0f;
	};
	struct Debris
	{
		Toshi::TVector3 vPosition;
		float fAngle = 0.0f;
		Toshi::TQuaternion qRotation;
	};
	struct View // how well each part can be seen from the camera's place
	{
		float fSlices;
		float fWalls;
	};

	bool UpdateFade(float deltaTime);
	void MoveRings(float deltaTime);
	void MoveSlices(float deltaTime);
	View GetView(float fade) const;
	float GetRadius(float slice, float factor) const;
	float GetFadeRadius() const;
	void DrawSlices(float alpha);
	void DrawWalls(float alpha);

	Toshi::TManagedPtr<AUnitProxy> m_pOwner;
	std::vector<Slice> m_aSlices; // from the bottom
	Ring m_aRings[NUM_RINGS] = {{0.5f, 2.6f}, {0.5f, 3.5f}, {0.5f, 0.0f}};
	Debris m_aDebris[NUM_DEBRIS];
	float m_fAlpha = 1.0f;
	float m_fFadeTime = 0.0f;
	Fade m_eFade = FADE_NONE;
	int m_iSound = -1;
	bool m_bHasFadedOut = false;
};
