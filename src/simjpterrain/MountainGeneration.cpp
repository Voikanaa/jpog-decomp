// The parts of ASimJPHeightFieldGeneration that place and make mountains.
#include "simjpterrain/ASimJPHeightFieldGeneration.h"
#include "simjpterrain/ASimJPTendrilsGeneration.h"
#include "simjpterrain/HeightGrid.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector2.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

using namespace Toshi;
using namespace jpog::simjpterrain;

namespace
{

using Tendril = ASimJPTendrilsGeneration::ASimJPSingleTendril;

// The square FastDiamondSquare fills at the moment.
struct DiamondSquare
{
	unsigned short m_usDepth; // the squares it works on
	bool m_bCenters;          // first their centres, then their edges
	unsigned short m_usBottom;
	unsigned short m_usLeft;
};
DiamondSquare g_oSquare;

struct Peak
{
	TVector2 position;
	float size;
};

float GetLandShare(float land, const float* sizes, int count)
{
	const float minusPi = -TMath::PI;
	float free = land;
	for (int i = 0; i < count; ++i)
		free = sizes[i] * sizes[i] * minusPi + free;
	return free;
}

} // namespace

// Places the mountains and makes them as large as they can get, but leaves enough land free.
// `positions` are kept if there is land.
void ASimJPHeightFieldGeneration::CalcMountainInfo(unsigned int worldWidth, unsigned int worldHeight,
                                                   TVector2* positions, float*& sizes, int count, int maxSize,
                                                   float minFreeLand, float maxFreeLand)
{
	const auto width = static_cast<float>(worldWidth);
	const auto height = static_cast<float>(worldHeight);
	const float scaleX = static_cast<float>(m_sWidth) / width;
	const float scaleY = static_cast<float>(m_sHeight) / height;
	const float land = static_cast<float>(worldHeight * worldWidth) * CalcPercentageLand(0.125f);
	const auto largest = static_cast<float>(maxSize);
	const auto fits = [&](int index, float moveX, float moveY)
	{ return DoesMountainFit(worldWidth, worldHeight, positions, sizes, count, index, moveX, moveY); };
	const auto placeRandomly = [&](TVector2& position)
	{
		const float x = (0.5f * m_oRand.GetFloat() + 0.25f) * width;
		const float y = (0.5f * m_oRand.GetFloat() + 0.25f) * height;
		position.Set(x, y);
	};
	const auto isOnLand = [&](const TVector2& position)
	{
		const int x = Truncate(position(0) * scaleX);
		const int y = Truncate(position(1) * scaleY);
		return x >= 0 && x < m_sWidth && y >= 0 && y < m_sHeight && m_ppfHeights[x][y] > 0.5f;
	};

	std::fill_n(sizes, std::max(count, 0), 0.0f);
	// The original searches forever if there is no room for a mountain.
	int attempts = 1000000;
	for (int i = 0; i < count; ++i)
	{
		for (;;)
		{
			while (!isOnLand(positions[i]))
			{
				if (--attempts < 0)
					return;
				placeRandomly(positions[i]);
			}
			sizes[i] = 2.0f;
			while (fits(i, 0.0f, 0.0f) && sizes[i] <= largest)
				sizes[i] += 1.0f;
			sizes[i] += -1.0f;
			if (sizes[i] > 1.0f)
				break;
			if (--attempts < 0)
				return;
			placeRandomly(positions[i]);
		}
	}

	for (int round = 0; round < 20; ++round)
	{
		for (int i = 0; i < count; ++i)
		{
			float& size = sizes[i];
			// Quirk `mountain-right`: a little to the side there may be room for a larger one. The original looks to
			// the right twice and never to the left.
			for (float move = 10.0f; move >= 0.0f && size < largest; move -= 1.0f)
			{
				if (fits(i, move, 0.0f))
				{
					positions[i].Set(move + positions[i](0), positions[i](1));
					size += 1.0f;
					break;
				}
			}
			for (float move = 10.0f; move >= 0.0f && size < largest; move -= 1.0f)
			{
				const bool down = fits(i, 0.0f, move);
				if (down || fits(i, 0.0f, -move))
				{
					positions[i].Set(positions[i](0), down ? move + positions[i](1) : positions[i](1) - move);
					size += 1.0f;
					break;
				}
			}
			size = std::min(size, largest);
			for (int grown = 0; fits(i, 0.0f, 0.0f) && size <= largest && grown <= 8; ++grown)
				size += 1.0f;
			size = std::min(size + -1.0f, largest);

			float free = GetLandShare(land, sizes, count) / land;
			if (free > maxFreeLand)
				continue;
			// Enough: only correct the sizes of random mountains now.
			for (int tries = 0; tries <= 100 && (free < minFreeLand || free > maxFreeLand); ++tries)
			{
				// The original goes on forever if all mountains are small.
				if (std::none_of(sizes, sizes + count, [](float other) { return other > 6.0f; }))
					return;
				int other;
				do
					other = m_oRand.GetInt(count);
				while (sizes[other] <= 6.0f);
				float& otherSize = sizes[other];
				if (free > maxFreeLand)
				{
					otherSize += 1.0f;
					const TVector2& position = positions[other];
					const bool isInside = position(0) - otherSize >= 0.0f && position(0) + otherSize < width &&
					                      position(1) - otherSize >= 0.0f && position(1) + otherSize < height;
					if (!isInside)
						otherSize += -1.0f;
				}
				else
				{
					otherSize += -1.0f;
				}
				otherSize = std::min(std::max(otherSize, 1.0f), largest);
				free = 1.0f / land * GetLandShare(land, sizes, count);
			}
			return;
		}
	}
}

// Whether a mountain, moved a little, stays on land, off the rivers and away from the others.
bool ASimJPHeightFieldGeneration::DoesMountainFit(unsigned int worldWidth, unsigned int worldHeight,
                                                  const TVector2* positions, float* sizes, int count, int index,
                                                  float moveX, float moveY)
{
	EnableScratchPad();
	const auto width = static_cast<float>(worldWidth);
	const auto height = static_cast<float>(worldHeight);
	const float x = positions[index](0) + moveX;
	const float y = positions[index](1) + moveY;
	const float radius = 4.0f + sizes[index];
	if (x - radius < 0.0f || y - radius < 0.0f || radius + x >= width || radius + y >= height)
		return false;
	for (int i = 0; i < count; ++i)
	{
		if (i == index)
			continue;
		const TVector2 distance(std::fabs(positions[i](0) - x), std::fabs(positions[i](1) - y));
		const float minDistance = sizes[i] * 0.7f + 0.7f * radius;
		if (distance.MagnitudeSq() < minDistance * minDistance)
			return false;
	}

	const float scaleX = static_cast<float>(m_sWidth) / width;
	const float scaleY = static_cast<float>(m_sHeight) / height;
	const auto getColumn = [&](float offset) { return Truncate((offset + x) * scaleX); };
	const auto getRow = [&](float offset) { return Truncate((offset + y) * scaleY); };
	const float step = TMath::PI * 0.0625f;
	for (float angle = 0.0f; angle < TMath::PI * 2.0f; angle += step)
	{
		const double cos = std::cos(static_cast<double>(angle));
		const double sin = std::sin(static_cast<double>(angle));
		const auto edgeX = static_cast<float>(cos * static_cast<double>(radius));
		const auto edgeY = static_cast<float>(sin * static_cast<double>(radius));
		if (m_ppfScratch[getColumn(edgeX)][getRow(edgeY)] == RIVER_MARK)
			return false;
		if (m_ppfHeights[getColumn(edgeX * 0.7f)][getRow(edgeY * 0.7f)] <= 0.05f)
			return false;
	}
	return true;
}

// The original finds no y either.
void ASimJPHeightFieldGeneration::GetInlandMountainPos(float& x, float, int size)
{
	ASimJPHeightFieldGeneration* smoothed = Copy();
	smoothed->Average(size);
	delete smoothed;
	int right = m_sWidth / 2;
	for (int y = 0; y < m_sHeight; ++y)
	{
		for (int column = m_sWidth / 2; column < m_sWidth; ++column)
		{
			if (m_ppfHeights[column][y] != 1.0f)
			{
				right = column;
				break;
			}
		}
	}
	x = static_cast<float>(right) * m_oRand.GetFloat();
	m_oRand.GetFloat();
}

// A mountain of several peaks in a square. The first one is as large as the square.
void ASimJPHeightFieldGeneration::CreateMountain(int peaks, int x, int y, int size, float steepness, float roughness,
                                                 bool tendrils, bool keepWater)
{
	EnableScratchPad();
	const auto mountainSize = static_cast<float>(size);
	std::vector<Peak> list(static_cast<std::size_t>(std::max(peaks, 1)));
	list[0].size = mountainSize;
	for (std::size_t i = 1; i < list.size(); ++i)
	{
		const float shrink = m_oRand.GetFloat() * 0.07f * mountainSize * static_cast<float>(i);
		float peakSize = 0.65f * mountainSize - shrink;
		if (peakSize <= 12.0f || peakSize >= mountainSize)
		{
			peakSize = m_oRand.GetFloat() * 12.0f + 8.0f;
			if (peakSize >= mountainSize)
				peakSize = std::max(mountainSize + -1.0f, 2.0f);
		}
		list[i].size = peakSize;
	}

	m_bKeepWater = keepWater;
	float ground = 0.0f;
	for (std::size_t i = 0; i < list.size() && peaks > 0; ++i)
	{
		Peak& peak = list[i];
		const float peakX = (mountainSize - peak.size) * m_oRand.GetFloat() + static_cast<float>(x);
		const float peakY = (mountainSize - peak.size) * m_oRand.GetFloat() + static_cast<float>(y);
		peak.position.Set(peakX, peakY);
		const int left = Truncate(peakX);
		const int top = Truncate(peakY);
		const int peakSize = Truncate(peak.size);
		const int right = left + peakSize;
		const int bottom = top + peakSize;
		// The original writes outside the field if a mountain doesn't fit.
		if (left < 0 || top < 0 || right >= m_sWidth || bottom >= m_sHeight)
			continue;
		if (i == 0)
			ground = m_ppfHeights[left][top];
		if (peakSize <= 0)
			continue;

		const int centerX = left + (peakSize >> 1);
		const int centerY = top + (peakSize >> 1);
		const float height = peak.size * steepness + -2.0f + ground;
		m_ppfScratch[centerX][centerY] = height;
		m_ppfHeights[centerX][centerY] = std::max(m_ppfHeights[centerX][centerY], height);
		const auto lower = [this](int column, int row, float offset)
		{ m_ppfScratch[column][row] = m_ppfHeights[column][row] + offset; };
		constexpr float CORNER = -2.828f;
		constexpr float EDGE = -2.0f;
		lower(left, top, CORNER);
		lower(left, bottom, CORNER);
		lower(right, top, CORNER);
		lower(right, bottom, CORNER);
		lower(centerX, top, EDGE);
		lower(centerX, bottom, EDGE);
		lower(left, centerY, EDGE);
		lower(right, centerY, EDGE);
		m_fRoughness = peak.size * 0.07f * roughness;
		FastDiamondSquare(static_cast<unsigned short>(bottom), static_cast<unsigned short>(top),
		                  static_cast<unsigned short>(left), static_cast<unsigned short>(right), 0);
	}

	if (!tendrils)
		return;
	for (int i = 0; i < peaks; ++i)
	{
		const Peak& peak = list[static_cast<std::size_t>(i)];
		const int peakSize = Truncate(peak.size);
		ASimJPTendrilsGeneration ridges(static_cast<short>(Truncate(peak.size * 0.05515625f)), 0.2f, 8, 3, 0.5f, 1.0f,
		                                20, 0.6f);
		ConvertToHeightField(&ridges, peakSize, peakSize, Truncate(peak.position(0)) + (peakSize >> 1),
		                     Truncate(peak.position(1)) + (peakSize >> 1), true, 2.5f, 5.0f);
	}
}

// Adds ridges to a mountain, which are the highest in its centre.
void ASimJPHeightFieldGeneration::ConvertToHeightField(ASimJPTendrilsGeneration* tendrils, int width, int height,
                                                       int centerX, int centerY, bool thick, float strength,
                                                       float radius)
{
	EnableScratchPad();
	const int halfWidth = width >> 1;
	const int halfHeight = height >> 1;
	const TVector2 center(static_cast<float>(centerX), static_cast<float>(centerY));
	const TVector2 halfSize(static_cast<float>(halfWidth), static_cast<float>(halfHeight));
	const float falloff = radius / static_cast<float>((width + height) >> 1);
	constexpr int MARGIN = 5;
	for (int x = std::max(centerX - halfWidth - MARGIN, 0); x < std::min<int>(centerX + halfWidth + MARGIN, m_sWidth);
	     ++x)
	{
		for (int y = std::max(centerY - halfWidth - MARGIN, 0);
		     y < std::min<int>(centerY + halfWidth + MARGIN, m_sHeight); ++y)
			m_ppfScratch[x][y] = 0.0f;
	}

	// The scratch pad has what the ridges added so far.
	const auto addPoint = [&](const TVector2& point, float pointStrength)
	{
		const int left = std::max(Truncate(point(0) - radius), 0);
		const int right = LimitEnd(Truncate(point(0) + radius), m_sWidth);
		const int top = std::max(Truncate(point(1) - radius), 0);
		const int bottom = LimitEnd(Truncate(point(1) + radius), m_sHeight);
		for (int x = left; x < right; ++x)
		{
			for (int y = top; y < bottom; ++y)
			{
				const float ground = m_ppfHeights[x][y];
				if (ground < 0.1f)
					continue;
				const float fromCenter =
				    static_cast<float>(std::abs(y - centerY)) + static_cast<float>(std::abs(x - centerX));
				const float limit = radius - fromCenter * falloff;
				if (limit <= 0.0f)
					continue;
				const float insideX = limit - std::fabs(point(0) - static_cast<float>(x));
				const float insideY = limit - std::fabs(point(1) - static_cast<float>(y));
				const float inside = insideY + insideX;
				if (inside <= 0.0f)
					continue;
				float ridge = (inside > limit + limit ? 1.0f : inside / (limit + limit)) * pointStrength;
				if (ground < 0.6f)
					ridge = (ground + -0.1f) * 2.0f * ridge;
				const float before = m_ppfScratch[x][y];
				if (before < ridge)
				{
					m_ppfHeights[x][y] = (ground - before) + ridge;
					m_ppfScratch[x][y] = ridge;
				}
			}
		}
	};

	tendrils->Normalize();
	for (int i = 0; i < tendrils->GetNumberOfTendrils(); ++i)
	{
		tendrils->GetTendril(i)->ResetTraversal();
		while (const Tendril* tendril = tendrils->GetTendril(i)->GetNext())
		{
			const TVector2 start(tendril->m_fX, tendril->m_fY);
			const TVector2 direction(tendril->m_fDirectionX, tendril->m_fDirectionY);
			const float extentX = std::fabs(direction(0));
			const float extentY = std::fabs(direction(1));
			const float step = 1.0f / (extentX <= extentY ? halfSize(1) * extentY : halfSize(0) * extentX);
			for (float t = 0.0f; t <= tendril->m_fLength; t += step)
			{
				TVector2 point = start + direction * t;
				const float pointStrength = (std::fabs(point(1)) + std::fabs(point(0))) * -0.5f + 1.0f;
				point.Multiply(halfSize);
				point.Add(center);
				if (thick)
					addPoint(point, pointStrength * strength);
				else
					m_ppfHeights[Truncate(point(0))][Truncate(point(1))] = 1.0f;
			}
		}
	}
}

// The caller uses depth 0: it goes through the square again and again, each time with squares of
// half the size, and calls itself for those.
bool ASimJPHeightFieldGeneration::FastDiamondSquare(unsigned short bottom, unsigned short top, unsigned short left,
                                                    unsigned short right, unsigned short depth)
{
	if (bottom == top || left == right)
		return false;
	const auto centerX = static_cast<unsigned short>(((right - left) >> 1) + left);
	const auto centerY = static_cast<unsigned short>(((bottom - top) >> 1) + top);
	const auto fillQuarters = [&](unsigned short nextDepth)
	{
		const bool bottomLeft = FastDiamondSquare(bottom, centerY, left, centerX, nextDepth);
		const bool bottomRight = FastDiamondSquare(bottom, centerY, centerX, right, nextDepth);
		const bool topLeft = FastDiamondSquare(centerY, top, left, centerX, nextDepth);
		const bool topRight = FastDiamondSquare(centerY, top, centerX, right, nextDepth);
		// Quirk `mountain-quarters`: the original only looks at the lower quarters of the whole square.
		return bottomLeft || bottomRight || (depth > 0 && (topLeft || topRight));
	};

	if (depth == 0)
	{
		g_oSquare = {1, true, bottom, left};
		for (bool isSquareLeft = true; isSquareLeft;)
		{
			g_oSquare.m_bCenters = true;
			fillQuarters(1);
			g_oSquare.m_bCenters = false;
			isSquareLeft = fillQuarters(1);
			++g_oSquare.m_usDepth;
			m_fRoughness *= 0.5f;
		}
		return false;
	}
	if (depth < g_oSquare.m_usDepth)
		return fillQuarters(static_cast<unsigned short>(depth + 1));
	if (depth > g_oSquare.m_usDepth)
		return false;

	float* const* source = m_bKeepWater ? m_ppfScratch : m_ppfHeights;
	const auto randomize = [this](float height) { return m_oRand.GetFloat2() * m_fRoughness + height; };
	// Only makes the land higher, never lower, and leaves the water alone.
	const auto setHeight = [this](int x, int y, float height)
	{
		float& ground = m_ppfHeights[x][y];
		if (m_bKeepWater && ground < m_fWaterLimit)
		{
			m_ppfScratch[x][y] = ground;
			return;
		}
		m_ppfScratch[x][y] = height;
		ground = m_bKeepWater ? std::max(ground, height) : height;
	};
	const bool isNarrow = right == left + 1;
	const bool isLow = bottom == top + 1;

	if (g_oSquare.m_bCenters)
	{
		const float sum = source[left][bottom] + source[right][bottom] + source[left][top] + source[right][top];
		const float height = randomize(sum * 0.25f);
		if (isNarrow && isLow)
			return false;
		if (isNarrow)
			setHeight(right, centerY, height);
		else if (isLow)
			setHeight(centerX, bottom, height);
		setHeight(centerX, centerY, height);
		return true;
	}

	if (isNarrow && isLow)
		return false;
	float bottomHeight;
	float leftHeight;
	if (m_bKeepWater)
	{
		bottomHeight = (source[right][bottom] + source[left][bottom]) * 0.5f;
		leftHeight = 0.5f * (source[left][top] + source[left][bottom]);
	}
	else
	{
		const float center = source[centerX][centerY];
		bottomHeight = (source[right][bottom] + source[left][bottom] + center) * 0.33f;
		leftHeight = (source[left][bottom] + source[left][top] + center) * 0.33f;
	}
	bottomHeight = randomize(bottomHeight);
	leftHeight = randomize(leftHeight);
	const int bottomX = isNarrow ? right : centerX;
	if (m_bKeepWater)
	{
		// The mountain ends at the edges of the square.
		if (left == g_oSquare.m_usLeft)
			leftHeight = std::min(leftHeight, m_ppfHeights[left][centerY]);
		if (bottom == g_oSquare.m_usBottom)
			bottomHeight = std::min(bottomHeight, m_ppfHeights[bottomX][bottom]);
	}
	setHeight(left, centerY, leftHeight);
	setHeight(bottomX, bottom, bottomHeight);
	return true;
}
