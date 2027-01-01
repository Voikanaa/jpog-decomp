#pragma once

#include "game/AFlyingModelParticles.h"

class ARoadPoint;

// Rats that run across a road (SimJP.exe; only the name is exported).
class ALandModelParticles : public AFlyingModelParticles
{
public:
	ALandModelParticles();

	void Initialize() override;
	void Deinitialize() override;
	unsigned int GetMinNumParticles() override;
	bool IsVisible() override;
	bool Update(float deltaTime) override; // until they have left the road

	void SetRoad(const ARoadPoint* road);

private:
	void PlaceRats(); // next to the road
	bool IsOnRoad() const;

	const ARoadPoint* m_pRoad; // null if it is gone: then they run on
	int m_iRoadX;
	int m_iRoadZ;
	bool m_bIsSeen;
};
