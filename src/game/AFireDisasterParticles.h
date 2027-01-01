#pragma once

#include "game/AArrayParticles.h"

#include <vector>

// A ring of fire that spreads over the land for a minute and burns the trees (SimJP.exe; only the name is exported).
// Nothing in the game creates it, and the original would write outside of its memory.
class AFireDisasterParticles : public AArrayParticles
{
public:
	AFireDisasterParticles();

	void Initialize() override;
	void Deinitialize() override;
	bool Update(float deltaTime) override;
	void Render() override;

private:
	struct Fire
	{
		Toshi::TVector3 vPosition;
		bool bIsVisible = false;
	};

	void Spread(float deltaTime);
	void Place(unsigned int index, int fire); // its particle near that fire

	std::vector<Fire> m_aFires;
	std::vector<int> m_aiFireOfParticle;
	std::vector<int> m_aiVisible; // fires that can be seen
	std::vector<int> m_aiNew;     // and couldn't before
	float m_fTime = 0.0f;
};
