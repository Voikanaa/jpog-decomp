#pragma once

#include "game/AParticles.h"
#include "toshi/kernel/math/TMatrix44.h"

#include <vector>

namespace Toshi
{
class TGFXFileInstanceObject;
class TSkeleton;
} // namespace Toshi

class AVisibleUnit;

// The lights of a building, at the bones of its model whose names are "l_" and a colour (SimJP.exe; only the name is
// exported). The steady ones shine only in the rain, the flashing ones always.
class ALensFlareParticles : public AParticles
{
public:
	enum Colour : unsigned char // our names
	{
		COLOUR_WHITE,
		COLOUR_RED,
		COLOUR_ORANGE,
		COLOUR_YELLOW,
		COLOUR_FLASHING_YELLOW,
		COLOUR_FLASHING_BLUE,
		NUM_COLOURS
	};

	ALensFlareParticles();

	void Initialize() override;
	void Deinitialize() override;
	unsigned int GetMinNumParticles() override; // all
	void SetNumParticles(unsigned int count) override;
	float GetFadeFactor() override;
	void SetSize(float start, float end) override;
	bool IsVisible() override;
	bool Update(float deltaTime) override; // until they have faded out
	void Render() override;
	virtual void Attach(Toshi::TGFXFileInstanceObject* model);

	void AddLight(const Toshi::TVector3& position, Colour colour);
	// Of the flashing and of the steady ones; 1 is full.
	void SetBrightness(float all, float steady);
	void SetFadeFactor(float factor) { m_fFadeFactor = factor; } // see GetFadeFactor

	void FadeIn(float seconds)
	{
		m_fFadeSpeed = 1.0f / seconds;
		m_eFade = FADE_IN;
	}
	// The effect ends when they can't be seen any more.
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

	// The steady ones.
	bool IsLit() const { return m_fLit > 0.0f && m_eLighting != FADE_OUT; }
	void LightUp(float seconds)
	{
		m_fLightingSpeed = 1.0f / seconds;
		m_eLighting = FADE_IN;
	}
	void Dim(float seconds)
	{
		m_fLightingSpeed = 1.0f / seconds;
		m_eLighting = FADE_OUT;
	}
	void SetLit(bool isLit)
	{
		m_fLit = isLit ? 1.0f : 0.0f;
		m_eLighting = FADE_DONE;
	}

protected:
	struct Light
	{
		Toshi::TVector3 vPosition;
		Colour eColour = COLOUR_WHITE;
		int iBone = 0; // of the model
	};

	enum Fade : int
	{
		FADE_IN,
		FADE_OUT,
		FADE_DONE
	};

	static bool IsFlashing(Colour colour) { return colour >= COLOUR_FLASHING_YELLOW; }
	static unsigned int GetLightColour(Colour colour);
	// Of a model that stands at `transform`.
	static std::vector<Light> FindLights(Toshi::TSkeleton& skeleton, const Toshi::TMatrix44& transform);
	static float GetSize(float smallest, float largest, float share);
	void AddLight(const Light& light);

	static bool s_bHasFlashed; // the flashing ones changed since the last frame

	std::vector<Light> m_aLights;
	Fade m_eFade;
	float m_fFade;
	float m_fFadeSpeed;
	Fade m_eLighting;
	float m_fLit;
	float m_fLightingSpeed;
	float m_fFadeFactor;
	float m_fSmallest;
	float m_fLargest;

private:
	static void Flash(float deltaTime);
	// Moves a value towards 1 or 0. False if it went out.
	static bool UpdateFade(Fade& fade, float& value, float speed, float deltaTime);

	static float s_fFlashTime;
};
