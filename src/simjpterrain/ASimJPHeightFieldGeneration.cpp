#include "simjpterrain/ASimJPHeightFieldGeneration.h"

#include "simjpterrain/HeightGrid.h"

#include <utility>

using namespace Toshi;
using namespace jpog::simjpterrain;

TRandom ASimJPHeightFieldGeneration::m_oRand;

ASimJPHeightFieldGeneration::ASimJPHeightFieldGeneration() : ASimJPHeightFieldGeneration(0, 0)
{
}

ASimJPHeightFieldGeneration::ASimJPHeightFieldGeneration(int width, int height)
    : m_ppfHeights(CreateGrid(width, height)), m_sWidth(static_cast<short>(width)),
      m_sHeight(static_cast<short>(height)), m_iHeights(height * width), m_uiSeed(0), m_ppfScratch(nullptr),
      m_fRoughness(10.0f), m_bKeepWater(false), m_fWaterLimit(0.2f), m_pKernel(nullptr)
{
}

// The original shares the heights between the copies, so that they are freed twice.
ASimJPHeightFieldGeneration::ASimJPHeightFieldGeneration(const ASimJPHeightFieldGeneration& other)
    : ASimJPHeightFieldGeneration(0, 0)
{
	*this = other;
}

ASimJPHeightFieldGeneration::~ASimJPHeightFieldGeneration()
{
	DeleteGrid(m_ppfHeights, m_sWidth);
	DeleteGrid(m_ppfScratch, m_sWidth);
}

ASimJPHeightFieldGeneration& ASimJPHeightFieldGeneration::operator=(const ASimJPHeightFieldGeneration& other)
{
	if (this == &other)
		return *this;
	const auto copy = [&other](float* const* from) -> float**
	{
		if (from == nullptr)
			return nullptr;
		float** grid = CreateGrid(other.m_sWidth, other.m_sHeight);
		ForEachCell(other.m_sWidth, other.m_sHeight, [&](int x, int y) { grid[x][y] = from[x][y]; });
		return grid;
	};
	DeleteGrid(m_ppfHeights, m_sWidth);
	DeleteGrid(m_ppfScratch, m_sWidth);
	m_ppfHeights = copy(other.m_ppfHeights);
	m_ppfScratch = copy(other.m_ppfScratch);
	m_sWidth = other.m_sWidth;
	m_sHeight = other.m_sHeight;
	m_iHeights = other.m_iHeights;
	m_uiSeed = other.m_uiSeed;
	m_fRoughness = other.m_fRoughness;
	m_bKeepWater = other.m_bKeepWater;
	m_fWaterLimit = other.m_fWaterLimit;
	m_pKernel = other.m_pKernel;
	return *this;
}

void ASimJPHeightFieldGeneration::SetKernel(TKernelInterface* kernel)
{
	m_pKernel = kernel;
}

TKernelInterface* ASimJPHeightFieldGeneration::GetKernel()
{
	return m_pKernel;
}

int ASimJPHeightFieldGeneration::GetWidth()
{
	return m_sWidth;
}

int ASimJPHeightFieldGeneration::GetHeight()
{
	return m_sHeight;
}

float ASimJPHeightFieldGeneration::GetData(int x, int y)
{
	return m_ppfHeights[x][y];
}

void ASimJPHeightFieldGeneration::SetData(int x, int y, float value)
{
	m_ppfHeights[x][y] = value;
}

float ASimJPHeightFieldGeneration::GetScratchData(int x, int y)
{
	return m_ppfScratch[x][y];
}

void ASimJPHeightFieldGeneration::SetScratchData(int x, int y, float value)
{
	m_ppfScratch[x][y] = value;
}

void ASimJPHeightFieldGeneration::EnableScratchPad()
{
	if (m_ppfScratch == nullptr)
		m_ppfScratch = CreateGrid(m_sWidth, m_sHeight);
}

void ASimJPHeightFieldGeneration::SwapBuffers()
{
	std::swap(m_ppfHeights, m_ppfScratch);
}

bool ASimJPHeightFieldGeneration::CheckHeight(float, float, unsigned int, unsigned int, unsigned int, unsigned int)
{
	return true;
}

void ASimJPHeightFieldGeneration::CheckSection(unsigned int, unsigned int)
{
}

void ASimJPHeightFieldGeneration::CheckAllSections()
{
}
