#include "game/AElectricFenceParticles.h"

#include "toshi/kernel/math/TMath.h"

#include <cmath>

using Toshi::TMath;
using Toshi::TVector3;

namespace
{

constexpr int NUM_SIZES = 3;
constexpr int MAX_WIRES = 7;
constexpr int CORNERS = 4;
constexpr int NUM_DIRECTIONS = 2; // along x and along z
constexpr int NUM_WIRES[NUM_SIZES] = {3, 6, 7};

// The side and the height of each wire.
struct Wire
{
	float fSide;
	float fHeight;
};
constexpr Wire WIRES[NUM_SIZES][MAX_WIRES] = {
    {{0.0f, 2.11f}, {0.0f, 4.01f}, {0.0f, 5.91f}},
    {{0.38f, 2.5f}, {0.38f, 4.35f}, {0.38f, 6.25f}, {-0.38f, 2.5f}, {-0.38f, 4.35f}, {-0.38f, 6.25f}},
    {{1.68f, 2.96f}, {1.68f, 4.86f}, {1.68f, 6.77f}, {-1.68f, 2.96f}, {-1.68f, 4.86f}, {-1.68f, 6.77f}, {0.0f, 9.52f}}};

struct Shapes
{
	TVector3 avWires[NUM_DIRECTIONS][NUM_SIZES][MAX_WIRES];
	TVector3 avFirst[NUM_DIRECTIONS][CORNERS]; // around a wire
	TVector3 avSecond[NUM_DIRECTIONS][CORNERS];

	Shapes()
	{
		constexpr float LENGTH = 10.0f;
		constexpr float WIDTH = 0.4f;
		for (int size = 0; size < NUM_SIZES; ++size)
		{
			for (int wire = 0; wire < NUM_WIRES[size]; ++wire)
			{
				TVector3 position(WIRES[size][wire].fSide, 0.0f, WIRES[size][wire].fHeight);
				position.RotateX(TMath::HALF_PI);
				avWires[1][size][wire] = position;
				position.RotateY(TMath::HALF_PI);
				avWires[0][size][wire] = position;
			}
		}
		for (int corner = 0; corner < CORNERS; ++corner)
		{
			const float x = (corner % 2 == 0 ? -LENGTH : LENGTH) * 0.5f;
			const float side = corner < 2 ? -WIDTH : WIDTH;
			avFirst[0][corner] = TVector3(x, side, 0.0f);
			avSecond[0][corner] = TVector3(x, 0.0f, side);
			for (auto* corners : {&avFirst, &avSecond})
			{
				TVector3& position = (*corners)[0][corner];
				position.RotateX(TMath::HALF_PI * 0.5f);
				(*corners)[1][corner] = position;
				(*corners)[1][corner].RotateY(TMath::HALF_PI);
			}
		}
	}
};

} // namespace

bool AElectricFenceParticles::m_bIsUpdated = false;
float AElectricFenceParticles::m_fPhase = 0.0f;
unsigned int AElectricFenceParticles::m_uiColour = 0;

void AElectricFenceParticles::Deinitialize()
{
	SetNumParticles(0);
}

unsigned int AElectricFenceParticles::GetVertsPerNumParticles(unsigned int count)
{
	return count * 2 * CORNERS;
}

unsigned int AElectricFenceParticles::GetMinNumParticles()
{
	return m_uiNumParticles / 2u;
}

bool AElectricFenceParticles::IsVisible()
{
	return IsBallVisible(m_vPosition, 10.0f);
}

void AElectricFenceParticles::SetFence(AParticleSystem::ELECTRICFENCE size, bool isAlongZ)
{
	m_bIsAlongZ = isAlongZ;
	if (size < 0 || size >= NUM_SIZES)
		return;
	m_eSize = size;
	m_uiNumParticles = static_cast<unsigned short>(NUM_WIRES[size]);
	m_uiNumVisible = m_uiNumParticles;
}

bool AElectricFenceParticles::Update(float deltaTime)
{
	constexpr float SPEED = 1.66666663f;
	if (m_bIsUpdated)
		return true;
	m_bIsUpdated = true;
	m_fPhase = deltaTime * SPEED + m_fPhase;
	const auto sine = static_cast<float>(std::sin(static_cast<double>(m_fPhase)));
	m_uiColour = GetColour(1.0f, 1.0f, 1.0f, 0.5f * ((sine + 1.0f) * 0.5f));
	return true;
}

void AElectricFenceParticles::Render()
{
	m_bIsUpdated = false;
	if (m_uiNumParticles == 0)
		return;
	static const Shapes shapes;
	const int direction = m_bIsAlongZ ? 1 : 0;
	DrawPictures(m_uiNumVisible * 2,
	             [&](int index, Vertex* corners)
	             {
		             const bool isFirst = index % 2 == 0;
		             const TVector3* shape = isFirst ? shapes.avFirst[direction] : shapes.avSecond[direction];
		             const TVector3& wire = shapes.avWires[direction][m_eSize][index / 2];
		             constexpr int ORDER[CORNERS] = {0, 2, 1, 3};
		             SetColour(corners, m_uiColour);
		             for (int i = 0; i < CORNERS; ++i)
		             {
			             corners[i].vPosition = shape[ORDER[i]] + wire + m_vPosition;
			             // The first one is mirrored.
			             corners[i].fU = (i < 2) == isFirst ? 1.0f : 0.0f;
			             corners[i].fV = i % 2 == 0 ? 1.0f : 0.0f;
		             }
	             });
}
