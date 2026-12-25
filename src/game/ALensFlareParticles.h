#pragma once

#include "toshi/kernel/math/TVector3.h"

namespace Toshi
{
class TSceneObject;
} // namespace Toshi

class AVisibleUnit;

// The lights of a building or vehicle, which fade in and out (SimJP.exe). Not written yet: only what finished code
// uses. Our names, since the original exports nothing of it.
class ALensFlareParticles
{
public:
	virtual ~ALensFlareParticles() = default;

	virtual void Attach(Toshi::TSceneObject* object) = 0; // to the locators of a model

	void SetPosition(const Toshi::TVector3& position) { m_vPosition = position; }

	void FadeIn(float seconds)
	{
		m_fFadeSpeed = 1.0f / seconds;
		m_eFade = FADE_IN;
	}
	// The particle system deletes it when it can't be seen any more.
	void FadeOut(float seconds)
	{
		m_fFadeSpeed = 1.0f / seconds;
		m_eFade = FADE_OUT;
	}
	void Show()
	{
		m_fFade = 1.0f;
		m_eFade = FADE_DONE;
	}

	// The weather can also hide them.
	bool IsHidden() const { return m_fHidden > 0.0f && m_eHiding != FADE_OUT; }
	void Hide(float seconds)
	{
		m_fHidingSpeed = 1.0f / seconds;
		m_eHiding = FADE_IN;
	}
	void Unhide(float seconds)
	{
		m_fHidingSpeed = 1.0f / seconds;
		m_eHiding = FADE_OUT;
	}
	void SetHidden(bool isHidden)
	{
		m_fHidden = isHidden ? 1.0f : 0.0f;
		m_eHiding = FADE_DONE;
	}

protected:
	enum Fade : int
	{
		FADE_IN,
		FADE_OUT,
		FADE_DONE
	};

	Toshi::TVector3 m_vPosition = Toshi::TVector3(0.0f, 0.0f, 0.0f); // original +0x08
	Fade m_eFade = FADE_IN;                                          // original +0x20
	float m_fFade = 0.0f;                                            // original +0x44
	float m_fFadeSpeed = 0.0f;
	Fade m_eHiding = FADE_DONE;
	float m_fHidden = 0.0f;
	float m_fHidingSpeed = 0.0f;
};

// Lights at the locators of a unit, which move with it.
class ALensFlareLocatorParticles : public ALensFlareParticles
{
public:
	virtual void AttachToUnit(AVisibleUnit& unit) = 0;
};
