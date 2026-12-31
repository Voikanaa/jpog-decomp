#pragma once

#include "game/AParticleSystem.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TVector3.h"

namespace Toshi
{
class TCString;
} // namespace Toshi

class ALocator;

// An effect at a locator of a building (SimJP.exe), such as the smoke when it is damaged: it plays while the health is
// in a range, and gets stronger towards its end. The settings are in Data/Particle/buildpar.txt. Our names: the
// original exports nothing of it.
class ABuildingParticles
{
public:
	enum Type : int
	{
		TYPE_SMOKE,
		TYPE_FIRE,
		TYPE_SPARKS,
		TYPE_SPLASH,
		TYPE_BEACON
	};

	explicit ABuildingParticles(ALocator& locator);
	ABuildingParticles(const ABuildingParticles&) = delete;
	ABuildingParticles& operator=(const ABuildingParticles&) = delete;
	~ABuildingParticles();

	void SetStartHealth(int health);
	void SetEndHealth(int health);
	void SetSettings(const Toshi::TCString& name); // from the file; nothing plays without
	void SetLinkedToAestheticEffect();             // plays only while that is active
	void Create(int health);

	void Update(float time); // the effect follows the health slowly
	void SetHealth(int health);
	void SetAestheticEffectActive(bool isActive);
	void SetRender(bool isRendered);

	Type GetType() const; // only with settings
	const char* GetSettingsName() const;
	bool HasSettings() const { return m_iSettings >= 0; }
	AParticles* GetParticles() const { return m_pParticles; }

	static void LoadSettings();

private:
	enum Flags : unsigned int
	{
		FLAG_STOPS_BELOW_END = 1, // or stays as strong as it can be
		FLAG_LINKED_TO_AESTHETIC_EFFECT = 2,
		FLAG_AESTHETIC_EFFECT_ACTIVE = 4
	};

	bool IsWaitingForAestheticEffect() const;
	float GetStrength(int health) const; // from 0 at the start to 1 at the end
	bool Start();
	void Stop();
	void Apply(float strength);
	void ApplyHealth(int health);

	int m_iStartHealth = 0;
	int m_iEndHealth = 0;
	int m_iShownHealth = 1000; // moves to the real one
	int m_iHealth = 1000;
	int m_iSettings = -1;
	unsigned int m_uiFlags = FLAG_STOPS_BELOW_END;
	AParticles* m_pParticles = nullptr; // while it plays
	Toshi::TVector3 m_vPosition;
	Toshi::TVector3 m_vDirection;
};

class ABuildingParticlesNode : public Toshi::TNodeList<ABuildingParticlesNode>::TNode
{
public:
	explicit ABuildingParticlesNode(ALocator& locator) : m_oParticles(locator) {}

	ABuildingParticles m_oParticles;
};
