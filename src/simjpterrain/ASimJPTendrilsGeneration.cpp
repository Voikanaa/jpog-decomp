#include "simjpterrain/ASimJPTendrilsGeneration.h"

#include "simjpterrain/ASimJPHeightFieldGeneration.h"
#include "toshi/kernel/math/TMath.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

using namespace Toshi;

namespace
{

using Tendril = ASimJPTendrilsGeneration::ASimJPSingleTendril;

// The originals of these copies share the branches, so that they are freed twice.
Tendril** CopyTendrils(Tendril* const* tendrils, short count)
{
	if (count <= 0)
		return nullptr;
	auto** copy = new Tendril*[static_cast<std::size_t>(count)];
	for (int i = 0; i < count; ++i)
		copy[i] = new Tendril(*tendrils[i]);
	return copy;
}

void DeleteTendrils(Tendril** tendrils, short count)
{
	for (int i = 0; i < count; ++i)
		delete tendrils[i];
	delete[] tendrils;
}

} // namespace

ASimJPTendrilsGeneration::ASimJPSingleTendril::ASimJPSingleTendril(float x, float y, float directionX, float directionY,
                                                                   float branchChance, int branchesLeft,
                                                                   int maxBranches, float spread, int depth,
                                                                   float lengthScale)
    : m_fX(x), m_fY(y), m_fDirectionX(directionX), m_fDirectionY(directionY), m_fLength(0.0f), m_sBranches(0),
      m_ppBranches(nullptr), m_sNextBranch(0), m_bVisited(false)
{
	if (depth <= 0)
		return;
	TRandom& random = ASimJPHeightFieldGeneration::m_oRand;
	random.GetFloat();
	random.GetFloat();
	int branches = 1;
	if (random.GetFloat() < branchChance)
	{
		branches = static_cast<int>(static_cast<float>(maxBranches) * random.GetFloat() + 1.0f);
		if (branches < branchesLeft)
		{
			branchesLeft -= branches;
		}
		else
		{
			branches = std::max(branchesLeft, 0);
			branchesLeft = 1;
		}
	}

	m_fLength = static_cast<float>(depth * 2) * lengthScale;
	const float scale = 1.0f / std::sqrt(directionX * directionX + directionY * directionY);
	m_fDirectionX = scale * directionX;
	m_fDirectionY = scale * directionY;
	if (depth == 1 || branches == 0)
		return;

	m_sBranches = static_cast<short>(branches);
	m_ppBranches = new ASimJPSingleTendril*[static_cast<std::size_t>(branches)];
	const float turn = 1.0f - 1.0f / static_cast<float>(depth);
	const float share = 1.0f / static_cast<float>(branches);
	for (int i = 0; i < branches; ++i)
	{
		const float turnX = turn * random.GetFloat2() * spread;
		const float turnY = turn * random.GetFloat2() * spread;
		m_ppBranches[i] =
		    new ASimJPSingleTendril(m_fDirectionX * m_fLength + x, m_fDirectionY * m_fLength + y,
		                            (turnX + directionX) * scale, (turnY + directionY) * scale, share * branchChance,
		                            branchesLeft, maxBranches, spread, depth - 1, share * lengthScale);
	}
}

ASimJPTendrilsGeneration::ASimJPSingleTendril::ASimJPSingleTendril(const ASimJPSingleTendril& other)
    : m_fX(other.m_fX), m_fY(other.m_fY), m_fDirectionX(other.m_fDirectionX), m_fDirectionY(other.m_fDirectionY),
      m_fLength(other.m_fLength), m_sBranches(other.m_sBranches),
      m_ppBranches(CopyTendrils(other.m_ppBranches, other.m_sBranches)), m_sNextBranch(other.m_sNextBranch),
      m_bVisited(other.m_bVisited)
{
}

ASimJPTendrilsGeneration::ASimJPSingleTendril::~ASimJPSingleTendril()
{
	DeleteTendrils(m_ppBranches, m_sBranches);
}

ASimJPTendrilsGeneration::ASimJPSingleTendril& ASimJPTendrilsGeneration::ASimJPSingleTendril::operator=(
    const ASimJPSingleTendril& other)
{
	if (this == &other)
		return *this;
	ASimJPSingleTendril** branches = CopyTendrils(other.m_ppBranches, other.m_sBranches);
	DeleteTendrils(m_ppBranches, m_sBranches);
	m_fX = other.m_fX;
	m_fY = other.m_fY;
	m_fDirectionX = other.m_fDirectionX;
	m_fDirectionY = other.m_fDirectionY;
	m_fLength = other.m_fLength;
	m_sBranches = other.m_sBranches;
	m_ppBranches = branches;
	m_sNextBranch = other.m_sNextBranch;
	m_bVisited = other.m_bVisited;
	return *this;
}

ASimJPTendrilsGeneration::ASimJPSingleTendril* ASimJPTendrilsGeneration::ASimJPSingleTendril::GetNext()
{
	for (; m_sNextBranch < m_sBranches; ++m_sNextBranch)
	{
		if (ASimJPSingleTendril* next = m_ppBranches[m_sNextBranch]->GetNext())
			return next;
	}
	if (m_bVisited)
		return nullptr;
	m_bVisited = true;
	return this;
}

void ASimJPTendrilsGeneration::ASimJPSingleTendril::ResetTraversal()
{
	m_bVisited = false;
	m_sNextBranch = 0;
	for (int i = 0; i < m_sBranches; ++i)
		m_ppBranches[i]->ResetTraversal();
}

ASimJPTendrilsGeneration::ASimJPTendrilsGeneration(short count, float branchChance, int branchesLeft, int maxBranches,
                                                   float, float lengthScale, int depth, float spread)
    : m_ppTendrils(nullptr), m_sTendrils(std::max<short>(count, 0))
{
	TRandom& random = ASimJPHeightFieldGeneration::m_oRand;
	float angle = static_cast<float>(random.GetInt(2000)) * 0.0015707960119470954f; // half a turn
	if (m_sTendrils == 0)
		return;
	m_ppTendrils = new ASimJPSingleTendril*[static_cast<std::size_t>(m_sTendrils)];
	const float share = 1.0f / static_cast<float>(m_sTendrils);
	for (int i = 0; i < m_sTendrils; ++i)
	{
		const auto x = static_cast<float>(std::sin(static_cast<double>(angle)));
		const auto y = static_cast<float>(std::cos(static_cast<double>(angle)));
		m_ppTendrils[i] = new ASimJPSingleTendril(0.0f, 0.0f, x, y, branchChance, branchesLeft, maxBranches, spread,
		                                          depth, lengthScale);
		angle = (2.0f * TMath::PI * share + -0.55f + angle) + random.GetFloat();
	}
}

ASimJPTendrilsGeneration::~ASimJPTendrilsGeneration()
{
	DeleteTendrils(m_ppTendrils, m_sTendrils);
}

ASimJPTendrilsGeneration& ASimJPTendrilsGeneration::operator=(const ASimJPTendrilsGeneration& other)
{
	if (this == &other)
		return *this;
	ASimJPSingleTendril** tendrils = CopyTendrils(other.m_ppTendrils, other.m_sTendrils);
	DeleteTendrils(m_ppTendrils, m_sTendrils);
	m_ppTendrils = tendrils;
	m_sTendrils = other.m_sTendrils;
	return *this;
}

void ASimJPTendrilsGeneration::Normalize()
{
	const auto forEach = [this](const auto& action)
	{
		for (int i = 0; i < m_sTendrils; ++i)
		{
			m_ppTendrils[i]->ResetTraversal();
			while (ASimJPSingleTendril* tendril = m_ppTendrils[i]->GetNext())
				action(*tendril);
		}
	};
	float extent = 0.0f;
	forEach(
	    [&extent](const ASimJPSingleTendril& tendril)
	    {
		    const float endX = tendril.m_fDirectionX * tendril.m_fLength + tendril.m_fX;
		    const float endY = tendril.m_fDirectionY * tendril.m_fLength + tendril.m_fY;
		    extent = std::max({extent, std::fabs(endX), std::fabs(endY)});
	    });
	if (extent == 0.0f)
		return;
	const float scale = 1.0f / extent;
	forEach(
	    [scale](ASimJPSingleTendril& tendril)
	    {
		    tendril.m_fX *= scale;
		    tendril.m_fY *= scale;
		    tendril.m_fLength *= scale;
	    });
}

int ASimJPTendrilsGeneration::GetNumberOfTendrils()
{
	return m_sTendrils;
}

ASimJPTendrilsGeneration::ASimJPSingleTendril* ASimJPTendrilsGeneration::GetTendril(int index)
{
	return m_ppTendrils[index];
}
