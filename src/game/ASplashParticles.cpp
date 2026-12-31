#include "game/ASplashParticles.h"

#include "game/ALocator.h"
#include "game/AUnit.h"
#include "game/ParkState.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TRandom.h"

#include <algorithm>

using Toshi::TMath;
using Toshi::TVector3;
using Toshi::TVector4;
using Library = AAnimParticleLibrary;

namespace
{

constexpr float GRAVITY = 9.8f;
constexpr float MIN_WEIGHT = 0.8f;   // the particles fall with different speeds: the first with 0.8 of the weight,
constexpr float WEIGHT_RANGE = 1.1f; // the last with nearly 1.9
constexpr float FADE_IN = 0.1f;      // the part of a life in which the effect appears

float GetRandom()
{
	return jpog::GetGameRandom().GetFloat();
}

float GetRandom2()
{
	return jpog::GetGameRandom().GetFloat2();
}

} // namespace

ASplashParticles::ASplashParticles()
{
	Reset();
}

ASplashParticles::~ASplashParticles() = default;

void ASplashParticles::Reset()
{
	m_uiFlags = 0;
	m_pOwner = nullptr;
	m_pLocator = nullptr;
	m_vDirection = TVector3::VEC_NEGY;
	m_vLocatorOffset = TVector3::VEC_ZERO;
	m_vLocatorDirection = TVector3::VEC_NEGY;
	m_fStartSizeRandom = 0.0f;
	m_fEndSizeRandom = 0.0f;
	m_fLifeLostRandom = 0.0f;
	m_fDirectionRandom = 0.0f;
	m_fForceRandom = 0.0f;
	m_fWeightRandom = 0.0f;
	m_fLifeLostPerSecond = 0.4f;
	m_fPause = 0.0f;
	m_eEmitSpeed = Library::EMIT_AT_ONCE;
	m_fEmitTime = 0.0f;
	m_iNumWanted = 0;
	m_iNumEmitted = 0;
	m_fTime = 0.0f;
	m_vStartColour = TVector4(1.0f, 1.0f, 1.0f, 1.0f);
	m_vEndColour = TVector4(1.0f, 1.0f, 1.0f, 1.0f);
	m_fForce = 11.43f;
	m_fRadius = 0.38f;
	m_fWeight = 1.88f;
}

void ASplashParticles::Deinitialize()
{
	AArrayParticles::Deinitialize();
	Reset();
}

void ASplashParticles::Initialize()
{
	m_fStartSize += GetRandom2() * m_fStartSizeRandom;
	m_fEndSize += GetRandom2() * m_fEndSizeRandom;
	m_fWeight += GetRandom2() * m_fWeightRandom;
	StartParticles(0, m_uiNumParticles);
	m_fTime = 0.0f;
	m_iNumWanted = m_uiNumParticles;
	m_uiNumParticles = 0;
	m_iNumEmitted = 0;
}

AUnit* ASplashParticles::GetOwner()
{
	return m_pOwner ? m_pOwner->GetUnit() : nullptr;
}

void ASplashParticles::SetNumParticles(unsigned int count)
{
	const int old = m_uiNumParticles;
	AArrayParticles::SetNumParticles(count);
	m_iNumWanted = m_uiNumParticles;
	m_uiNumVisible = std::max(m_uiNumVisible, m_uiNumParticles);
	StartParticles(old, m_uiNumParticles);
}

void ASplashParticles::SetSetting(const Library::AAnimParticleSetting& setting)
{
	SetNumParticles(0);
	m_fStartSizeRandom = setting.m_fStartSizeRandom; // not the one of the end
	m_fLifeLostPerSecond = setting.m_fLifeLostPerSecond;
	m_fLifeLostRandom = setting.m_fLifeLostRandom;
	SetForceRandoms(setting.m_fDirectionRandom, setting.m_fForceRandom, setting.m_fWeightRandom);
	SetColours(setting.m_vStartColour, setting.m_vEndColour);
	m_fWeight = setting.m_fWeight;
	m_fForce = setting.m_fEjectForce;
	m_fRadius = setting.m_fEjectRadius;
	SetSize(setting.m_fStartSize, setting.m_fEndSize);
	SetEmission(setting.m_eEmitSpeed, setting.m_fEmitTime);
	SetLooping(setting.m_bLoop);
	SetConstant(setting.m_bConstant);
	SetChangingColour(true);
	SetNumParticles(setting.m_iNumParticles);
}

void ASplashParticles::SetEmission(EmitSpeed speed, float seconds)
{
	m_eEmitSpeed = speed;
	m_fEmitTime = seconds;
}

void ASplashParticles::SetColours(const TVector4& start, const TVector4& end)
{
	m_vStartColour = start;
	m_vEndColour = end;
}

void ASplashParticles::SetForceRandoms(float direction, float force, float weight)
{
	m_fDirectionRandom = direction;
	m_fForceRandom = force;
	m_fWeightRandom = weight;
}

void ASplashParticles::SetOwner(AUnit* unit)
{
	SetFlag(FLAG_OWNED, unit != nullptr);
	if (unit != nullptr)
		m_pOwner = jpog::GetUnitProxy(*unit);
	else
		m_pOwner = nullptr;
}

void ASplashParticles::SetLocatorOffset(const TVector3& offset, bool isInWorld)
{
	m_vLocatorOffset = offset;
	SetFlag(FLAG_OFFSET_IN_WORLD, isInWorld);
}

void ASplashParticles::SetLocatorDirection(const TVector3& direction, bool isInWorld)
{
	m_vLocatorDirection = direction;
	SetFlag(FLAG_DIRECTION_IN_WORLD, isInWorld);
}

void ASplashParticles::SetFlag(Flags flag, bool isSet)
{
	m_uiFlags = isSet ? m_uiFlags | flag : m_uiFlags & ~static_cast<unsigned int>(flag);
}

ASplashParticles::Axes ASplashParticles::GetLocatorAxes() const
{
	Axes axes;
	if (m_pLocator != nullptr)
	{
		m_pLocator->GetForwardX(axes.x);
		m_pLocator->GetForwardY(axes.y);
		m_pLocator->GetForwardZ(axes.z);
	}
	return axes;
}

float ASplashParticles::GetRandomForce() const
{
	return GetRandom2() * m_fForceRandom + m_fForce;
}

TVector3 ASplashParticles::GetRandomVector(float size) const
{
	const float x = GetRandom2() * size;
	const float y = GetRandom2() * size;
	const float z = GetRandom2() * size;
	return {x, y, z};
}

// Each axis has a force of its own.
TVector3 ASplashParticles::GetLocatorVelocity(const Axes& axes) const
{
	TVector3 velocity = axes.x * (GetRandomForce() * m_vLocatorDirection.x);
	velocity.Add(axes.y * m_vLocatorDirection.y * GetRandomForce());
	velocity.Add(axes.z * m_vLocatorDirection.z * GetRandomForce());
	return velocity;
}

void ASplashParticles::StartParticles(int first, int end)
{
	const Axes axes = GetLocatorAxes();
	for (int i = first; i < end; ++i)
	{
		Particle& particle = m_aParticles[i];
		particle.vPosition = m_vPosition + GetRandomVector(m_fRadius);
		particle.vVelocity = HasFlag(FLAG_DIRECTION_IN_WORLD) || m_pLocator == nullptr ? m_vDirection * GetRandomForce()
		                                                                               : GetLocatorVelocity(axes);
		particle.vVelocity.Add(GetRandomVector(m_fDirectionRandom));
		if (HasFlag(FLAG_ON_THE_WAY))
		{
			particle.fLife = GetRandom();
			particle.vPosition.Add(particle.vVelocity * (1.0f - particle.fLife));
		}
		else if (HasFlag(FLAG_CONSTANT))
		{
			particle.fLife = 1.0f - GetRandom() * m_fLifeLostRandom;
		}
		else
		{
			particle.fLife = GetRandom2() * m_fLifeLostRandom + 1.0f;
		}
		TVector4 colour;
		colour.Lerp(m_vEndColour, m_vStartColour, particle.fLife);
		particle.uiColour = GetColour(colour.x, colour.y, colour.z, colour.w);
	}
}

// How many there are after `time`.
int ASplashParticles::GetNumEmitted(float time) const
{
	if (m_fEmitTime < time)
		return m_iNumWanted;
	if (m_iNumWanted == 0)
		return 0;
	const float part = time / m_fEmitTime;
	const float left = 1.0f - part;
	float share;
	switch (m_eEmitSpeed)
	{
	case Library::EMIT_AT_ONCE:
		return m_iNumWanted;
	case Library::EMIT_LINEAR:
		share = part;
		break;
	case Library::EMIT_SQUARE:
		share = part * part;
		break;
	case Library::EMIT_INVERSE_SQUARE:
		share = 1.0f - left * left;
		break;
	case Library::EMIT_CUBE:
		share = part * (part * part);
		break;
	case Library::EMIT_INVERSE_CUBE:
		share = 1.0f - left * (left * left);
		break;
	default:
		return m_uiNumParticles;
	}
	return TMath::TruncToInt(share * static_cast<float>(m_iNumWanted - 1)) + 1;
}

void ASplashParticles::EmitParticle(Particle& particle, const Axes& axes) const
{
	particle.vPosition = m_vPosition;
	particle.vPosition.x += GetRandom2() * m_fRadius;
	if (!HasFlag(FLAG_FLAT))
		particle.vPosition.y += GetRandom2() * m_fRadius;
	particle.vPosition.z += GetRandom2() * m_fRadius;
	if (HasFlag(FLAG_OFFSET_IN_WORLD))
	{
		particle.vPosition.Add(m_vLocatorOffset);
	}
	else
	{
		particle.vPosition.Add(axes.x * m_vLocatorOffset.x);
		particle.vPosition.Add(axes.y * m_vLocatorOffset.y);
		particle.vPosition.Add(axes.z * m_vLocatorOffset.z);
	}
	if (HasFlag(FLAG_DIRECTION_IN_WORLD))
	{
		particle.vVelocity = m_vLocatorDirection * m_fForce;
		particle.vVelocity.x += GetRandom2() * m_fForceRandom;
		if (!HasFlag(FLAG_FLAT))
			particle.vVelocity.y += GetRandom2() * m_fForceRandom;
		particle.vVelocity.z += GetRandom2() * m_fForceRandom;
	}
	else
	{
		particle.vVelocity = GetLocatorVelocity(axes);
	}
	particle.vVelocity.Add(GetRandomVector(m_fDirectionRandom));
}

void ASplashParticles::RestartParticle(Particle& particle) const
{
	particle.vPosition = m_vPosition + GetRandomVector(m_fRadius);
	particle.fLife = 1.0f - GetRandom() * m_fLifeLostRandom;
	particle.vVelocity = m_vDirection * GetRandomForce();
	particle.vVelocity.Add(GetRandomVector(m_fDirectionRandom));
}

bool ASplashParticles::Update(float deltaTime)
{
	if (HasFlag(FLAG_OWNED) && GetOwner() == nullptr)
	{
		SetFlag(FLAG_OWNED, false);
		m_pLocator = nullptr;
	}
	m_fTime += deltaTime;
	m_uiNumParticles = static_cast<unsigned short>(GetNumEmitted(m_fTime));
	if (m_pLocator != nullptr)
	{
		m_pLocator->GetTranslate(m_vPosition);
	}
	else
	{
		SetFlag(FLAG_OFFSET_IN_WORLD, true);
		SetFlag(FLAG_DIRECTION_IN_WORLD, true);
	}
	const int count = m_uiNumParticles;
	if (m_iNumEmitted < count)
	{
		const Axes axes = GetLocatorAxes();
		for (int i = m_iNumEmitted; i < count; ++i)
			EmitParticle(m_aParticles[i], axes);
	}
	m_iNumEmitted = count;

	const float fadeTime = 1.0f / m_fLifeLostPerSecond * FADE_IN;
	const float fade = fadeTime <= m_fTime ? 1.0f : m_fTime / fadeTime;
	bool isOver = true;
	for (int i = 0; i < count; ++i)
	{
		Particle& particle = m_aParticles[i];
		particle.fLife -= m_fLifeLostPerSecond * deltaTime;
		if (!(particle.fLife > 0.0f))
		{
			if (!HasFlag(FLAG_CONSTANT))
			{
				particle.fLife = 0.0f;
				continue;
			}
			RestartParticle(particle);
		}
		TVector3 step;
		step.Multiply(particle.vVelocity, deltaTime);
		particle.vVelocity.y += m_fWeight *
		                        (static_cast<float>(i) * (WEIGHT_RANGE / static_cast<float>(count)) + MIN_WEIGHT) *
		                        deltaTime * GRAVITY;
		particle.vPosition.Add(step);
		TVector4 colour = m_vStartColour;
		if (HasFlag(FLAG_CHANGES_COLOUR))
			colour.Lerp(m_vEndColour, m_vStartColour, particle.fLife);
		particle.uiColour = GetColour(colour.x, colour.y, colour.z, fade * colour.w);
		isOver = false;
	}

	m_fTime += deltaTime;
	if (isOver && HasFlag(FLAG_CONSTANT))
	{
		isOver = false;
	}
	else if (isOver && HasFlag(FLAG_LOOPING))
	{
		if (m_fTime > m_fPause)
		{
			m_fTime = 0.0f;
			for (int i = 0; i < count; ++i)
				RestartParticle(m_aParticles[i]);
		}
		isOver = false;
	}
	return m_uiNumParticles != m_iNumWanted || !isOver;
}
