#pragma once

#include "game/AAnimParticleLibrary.h"

class ALocator;
class AUnit;

// Many small pictures that fly out of a place (SimJP.exe): dust, splashes, smoke and fire. Not written yet: only what
// finished code uses. Our names, since the original exports nothing of it.
class ASplashParticles
{
public:
	enum Material : int
	{
		MATERIAL_SMOKE = 0,
		MATERIAL_FIRE = 1,
		MATERIAL_WATER = 7
	};

	virtual ~ASplashParticles() = default;

	// Everything of the setting, with its places.
	virtual void SetSetting(const AAnimParticleLibrary::AAnimParticleSetting& setting) = 0;

	virtual void SetNumParticles(int count) = 0;
	virtual int GetNumParticles() const = 0;
	virtual void SetMaterial(Material material) = 0;
	virtual void SetColours(const Toshi::TVector4& start, const Toshi::TVector4& end) = 0;
	virtual void SetLifeLostPerSecond(float life) = 0;
	virtual void SetEmission(AAnimParticleLibrary::EmitSpeed speed, float seconds) = 0;
	// What is added to these values by chance.
	virtual void SetLifeLostRandom(float life) = 0;
	virtual void SetForceRandoms(float direction, float force, float weight) = 0;
	virtual void SetOwner(AUnit* unit) = 0; // see jpog::StopOwnedParticles
	virtual void SetLocator(ALocator* locator) = 0;
	virtual void SetLooping(bool isLooping) = 0;
	virtual void SetConstant(bool isConstant) = 0;
};
