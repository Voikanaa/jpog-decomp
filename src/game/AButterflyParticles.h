#pragma once

#include "game/ASwarmParticles.h"

#include <vector>

// Butterflies over a part of the park (SimJP.exe; only the name is exported). Each has four triangles. Their wings move
// in one of four ways, which all effects share.
class AButterflyParticles : public ASwarmParticles
{
public:
	AButterflyParticles();

	void Initialize() override;
	void SetNumParticles(unsigned int count) override;
	unsigned int GetVertsPerNumParticles(unsigned int count) override;
	bool Update(float deltaTime) override;
	void Render() override;

private:
	struct Flight
	{
		float fSpeed = 0.0f;
		float fAngle = 0.0f;
	};
	struct Wings
	{
		float fAngle;
		float fAngleSpeed;
		float fTip; // heights, and the width of a wing
		float fBody;
		float fWidth;
	};
	static constexpr int NUM_WINGS = 4;

	void PlaceButterflies(unsigned int first, unsigned int end);
	static void MoveWings(float deltaTime); // once for each picture

	static bool m_bHaveWingsSpeed;
	static bool m_bHaveWingsMoved;
	static Wings m_aWings[NUM_WINGS];

	std::vector<Flight> m_aFlights;
	float m_fTurnTime; // until one of them turns a bit
};
