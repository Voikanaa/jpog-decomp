#pragma once

#include "game/AAnimParticleLibrary.h"
#include "game/AArrayParticles.h"
#include "game/AUnitProxy.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/math/TVector4.h"

class ALocator;

// Particles that fly out in a direction and fall: water, dust and smoke (SimJP.exe; only the name is exported). They
// can follow a locator of a model. Most of them come from a setting of the AAnimParticleLibrary.
class ASplashParticles : public AArrayParticles
{
public:
	using EmitSpeed = AAnimParticleLibrary::EmitSpeed;

	ASplashParticles();
	~ASplashParticles() override;

	void Initialize() override;
	void Deinitialize() override;
	AUnit* GetOwner() override; // null if there is none, or it doesn't exist any more
	void SetNumParticles(unsigned int count) override;
	bool Update(float deltaTime) override;

	void SetSetting(const AAnimParticleLibrary::AAnimParticleSetting& setting);

	void SetDirection(const Toshi::TVector3& direction) { m_vDirection = direction; }
	void SetForce(float force) { m_fForce = force; }
	void SetRadius(float radius) { m_fRadius = radius; } // of the place where they start
	void SetWeight(float weight) { m_fWeight = weight; }
	void SetEmission(EmitSpeed speed, float seconds);
	void SetColours(const Toshi::TVector4& start, const Toshi::TVector4& end);
	void SetStartColour(const Toshi::TVector4& colour) { m_vStartColour = colour; }
	void SetEndColour(const Toshi::TVector4& colour) { m_vEndColour = colour; }
	void SetPause(float seconds) { m_fPause = seconds; } // before looping particles start again

	// What is added to these values by chance.
	void SetStartSizeRandom(float size) { m_fStartSizeRandom = size; }
	void SetLifeLostRandom(float life) { m_fLifeLostRandom = life; }
	void SetDirectionRandom(float direction) { m_fDirectionRandom = direction; }
	void SetForceRandom(float force) { m_fForceRandom = force; }
	void SetForceRandoms(float direction, float force, float weight);

	void SetOwner(AUnit* unit); // see AParticleSystem::StopOwnedParticles; the locator is forgotten with the unit
	void SetLocator(ALocator* locator) { m_pLocator = locator; }
	const ALocator* GetLocator() const { return m_pLocator; }
	// The place where they start and their direction, with the axes of the locator unless they are in the world's.
	void SetLocatorOffset(const Toshi::TVector3& offset, bool isInWorld);
	void SetLocatorDirection(const Toshi::TVector3& direction, bool isInWorld);

	void SetFlat(bool isFlat) { SetFlag(FLAG_FLAT, isFlat); }                       // starts at the same height
	void SetLooping(bool isLooping) { SetFlag(FLAG_LOOPING, isLooping); }           // all start again together
	void SetConstant(bool isConstant) { SetFlag(FLAG_CONSTANT, isConstant); }       // each starts again when it ends
	void SetChangingColour(bool changes) { SetFlag(FLAG_CHANGES_COLOUR, changes); } // or only the first one
	void SetOnTheWay(bool isOnTheWay) { SetFlag(FLAG_ON_THE_WAY, isOnTheWay); }     // starts anywhere on the way
	bool IsLooping() const { return HasFlag(FLAG_LOOPING); }
	bool IsConstant() const { return HasFlag(FLAG_CONSTANT); }
	float GetEmitTime() const { return m_fEmitTime; }

protected:
	enum Flags : unsigned int // our names
	{
		FLAG_OFFSET_IN_WORLD = 0x1,
		FLAG_DIRECTION_IN_WORLD = 0x2,
		FLAG_OWNED = 0x4,
		FLAG_FLAT = 0x8, // starts at the same height
		FLAG_CHANGES_COLOUR = 0x10,
		FLAG_LOOPING = 0x20,
		FLAG_CONSTANT = 0x40,
		FLAG_ON_THE_WAY = 0x80
	};

	void SetFlag(Flags flag, bool isSet);
	bool HasFlag(Flags flag) const { return (m_uiFlags & flag) != 0; }

	Toshi::TVector4 m_vStartColour;
	Toshi::TVector4 m_vEndColour;

private:
	struct Axes
	{
		Toshi::TVector3 x;
		Toshi::TVector3 y;
		Toshi::TVector3 z;
	};

	void Reset();
	Axes GetLocatorAxes() const;
	float GetRandomForce() const;
	Toshi::TVector3 GetRandomVector(float size) const;
	Toshi::TVector3 GetLocatorVelocity(const Axes& axes) const;
	void StartParticles(int first, int end); // as if there was no emission
	void EmitParticle(Particle& particle, const Axes& axes) const;
	void RestartParticle(Particle& particle) const;
	int GetNumEmitted(float time) const;

	int m_iNumEmitted; // so far; m_uiNumParticles is how many there should be now
	int m_iNumWanted;  // in the end
	float m_fTime;     // since the start; it counts twice as fast, as in the original
	Toshi::TVector3 m_vDirection;
	float m_fRadius;
	float m_fForce;
	float m_fWeight;
	float m_fPause;
	EmitSpeed m_eEmitSpeed;
	float m_fEmitTime;
	float m_fStartSizeRandom;
	float m_fEndSizeRandom;
	float m_fLifeLostRandom;
	float m_fDirectionRandom;
	float m_fForceRandom;
	float m_fWeightRandom;
	Toshi::TVector3 m_vLocatorOffset;
	Toshi::TVector3 m_vLocatorDirection;
	unsigned int m_uiFlags;
	ALocator* m_pLocator;
	Toshi::TManagedPtr<AUnitProxy> m_pOwner;
};
