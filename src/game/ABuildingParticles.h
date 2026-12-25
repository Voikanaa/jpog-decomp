#pragma once

#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/math/TVector3.h"

namespace Toshi
{
class TCString;
} // namespace Toshi

class ALocator;
class AParticles;

// An effect at a locator of a building (SimJP.exe), such as the smoke when it is damaged: it plays while the health is
// in a range, and gets stronger towards its end. The settings are in Data/Particle/buildpar.txt. Our names: the
// original exports nothing of it.
class ABuildingParticles
{
public:
	explicit ABuildingParticles(ALocator& locator);

	void SetStartHealth(int health);
	void SetEndHealth(int health);
	void SetSettings(const Toshi::TCString& name); // from the file
	void SetLinkedToAestheticEffect();             // plays only while that is active
	void Create(int health);

	void Update(float time);
	void SetHealth(int health);
	void SetAestheticEffectActive(bool isActive);
	void SetRender(bool isRendered);

	static void LoadSettings();

private:
	enum Flags : unsigned int
	{
		FLAG_1 = 1,
		FLAG_LINKED_TO_AESTHETIC_EFFECT = 2,
		FLAG_AESTHETIC_EFFECT_ACTIVE = 4
	};

	int m_iStartHealth = 0;
	int m_iEndHealth = 0;
	int m_iOldHealth = 1000;
	int m_iHealth = 1000;
	int m_iSettings = -1;
	unsigned int m_uiFlags = FLAG_1;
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
