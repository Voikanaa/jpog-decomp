// The parts of ASimJPHeightFieldGeneration that make an island: its shape, rivers, hills and sea floor.
#include "simjpterrain/APerlinNoise.h"
#include "simjpterrain/ASimJPHeightField.h"
#include "simjpterrain/ASimJPHeightFieldGeneration.h"
#include "simjpterrain/ASimJPRiverGeneration.h"
#include "simjpterrain/HeightGrid.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/strings/TCString.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

using namespace Toshi;
using namespace jpog::simjpterrain;

namespace
{

constexpr unsigned int NUBLAR_SEED = 0x3ad81337;
constexpr int MOUNTAIN_PEAKS = 4;

float GetWorldScale(int size, unsigned int worldSize)
{
	return static_cast<float>(size) / static_cast<float>(worldSize);
}

float GetLength(float x, float y)
{
	return std::sqrt(y * y + x * x);
}

// Longer rivers have more points and larger bends.
float GetRiverSize(float length, float worldWidth)
{
	return length / worldWidth * 0.8f + 0.2f;
}

// Where a river starts or ends: rivers run from one edge of the island to another.
struct RiverEnd
{
	int x = 0;
	int y = 0;
	TVector2 GetVector() const { return TVector2(static_cast<float>(x), static_cast<float>(y)); }
};

struct RiverEnds
{
	RiverEnd start;
	RiverEnd end;
};

class RiverPlacement
{
public:
	RiverPlacement(TRandom& random, int width, int height) : m_oRandom(random), m_iWidth(width), m_iHeight(height) {}
	int GetLastX() const { return m_iWidth - 1; }
	int GetLastY() const { return m_iHeight - 1; }

	// A river from edge to edge. The first one only runs from side to side.
	void PlaceRiver(RiverEnds& river, bool isFirst)
	{
		RiverEnd& start = river.start;
		RiverEnd& end = river.end;
		const int direction = m_oRandom.GetInt(6);
		switch (isFirst ? direction & 1 : direction)
		{
		case 0:
			start = {RandomX(), 0};
			end = {RandomX(), GetLastY()};
			break;
		case 1:
			start = {0, RandomY()};
			end = {GetLastX(), RandomY()};
			break;
		case 2:
			start = {0, RandomY()};
			end = {RandomX(), GetLastY()};
			break;
		case 3:
			start = {RandomX(), 0};
			end = {GetLastX(), RandomY()};
			break;
		case 4:
			start = {0, RandomY()};
			end = {RandomX(), 0};
			break;
		default:
			start = {RandomX(), 0};
			end = {0, RandomY()};
			break;
		}
	}

	// The end of a branch, whose start is already known.
	void PlaceBranch(RiverEnds& river)
	{
		RiverEnd& end = river.end;
		switch (m_oRandom.GetInt(6))
		{
		case 0:
			end = {RandomX(), 0};
			break;
		case 1:
			end = {0, RandomY()};
			break;
		case 2:
			end = {GetLastX(), RandomY()};
			break;
		case 3:
			end = {RandomX(), GetLastY()};
			break;
		case 4:
			if (m_oRandom.GetInt(2) == 0)
				end = {RandomX(), 0};
			else
				end = {0, RandomY()};
			break;
		default:
			if (m_oRandom.GetInt(2) == 0)
				end = {GetLastX(), RandomY()};
			else
				end = {RandomX(), GetLastY()};
			break;
		}
	}

	// How close a start or an end is to one of another river on the same edge, up to 100.
	float GetDistance(const RiverEnds& river, const TVector2& otherStart, const TVector2& otherEnd,
	                  float distance) const
	{
		const auto compare = [&distance](bool sameEdge, int position, float other)
		{
			if (sameEdge)
				distance = std::min(distance, std::fabs(static_cast<float>(position) - other));
		};
		const auto lastX = static_cast<float>(GetLastX());
		const auto lastY = static_cast<float>(GetLastY());
		compare(river.start.y == 0 && otherStart(1) == 0.0f, river.start.x, otherStart(0));
		compare(river.end.y == GetLastY() && otherEnd(1) == lastY, river.end.x, otherEnd(0));
		compare(river.start.x == 0 && otherStart(0) == 0.0f, river.start.y, otherStart(1));
		compare(river.end.x == GetLastX() && otherEnd(0) == lastX, river.end.y, otherEnd(1));
		return distance;
	}

private:
	static constexpr int MARGIN = 25;

	int RandomX() { return m_oRandom.GetInt(MARGIN, m_iWidth - 2 * MARGIN); }
	int RandomY() { return m_oRandom.GetInt(MARGIN, m_iHeight - 2 * MARGIN); }

	TRandom& m_oRandom;
	int m_iWidth;
	int m_iHeight;
};

// Whether a straight line crosses a river anywhere but at its own start.
bool Crosses(const RiverEnds& line, ASimJPRiverGeneration& river)
{
	const TVector2 start = line.start.GetVector();
	const TVector2 end = line.end.GetVector();
	const int points = river.GetNoOfPoints();
	TVector2 from;
	river.GetPoint(0, from(0), from(1));
	for (int i = 1; i < points - 5; i += std::max(points >> 4, 1))
	{
		TVector2 to;
		river.GetPoint(i, to(0), to(1));
		TVector2 crossing;
		if (!TMath::LineSegmentVsLineSegment2D(start, end, from, to, crossing))
			from = to;
		else if (std::fabs(crossing(0) - start(0)) >= 2.0f || std::fabs(crossing(1) - start(1)) >= 2.0f)
			return true;
	}
	return false;
}

// Makes everything higher than -10 at an edge of the field lower, so that the sea is deep there.
// `getHeight(i)` is the i-th height from the edge.
template <class GetHeight> void LowerEdge(int size, float slope, const GetHeight& getHeight)
{
	constexpr float EDGE_HEIGHT = -10.0f;
	float limit = EDGE_HEIGHT;
	float excess = getHeight(0) - limit;
	for (int i = 0; i < size && getHeight(i) > limit; ++i)
	{
		getHeight(i) = getHeight(i) - excess;
		limit += slope;
		excess -= slope;
		if (excess <= 0.0f)
			break;
	}
}

} // namespace

void ASimJPHeightFieldGeneration::CreateEntireIsland(unsigned int seed, float beachHeight, float falloff,
                                                     float roundness, float hillHeight, int mountains,
                                                     int maxMountainSize, int mountainHeight, int rivers,
                                                     int maxBranches, float minFreeLand, float maxFreeLand,
                                                     float waterHeight)
{
	const auto width = static_cast<unsigned int>(m_sWidth);
	const auto height = static_cast<unsigned int>(m_sHeight);
	m_uiSeed = seed;
	m_oRand.SetSeed(seed);
	CreateIslandShape(width, height, roundness, m_oRand.GetInt(2) != 0 ? ISLAND_SHAPE_SQUARE : ISLAND_SHAPE_ROUND);

	std::vector<TVector2> riverStarts(static_cast<std::size_t>(std::max(rivers, 0)));
	std::vector<TVector2> riverEnds(riverStarts.size());
	if (rivers > 0)
		CreateRivers(width, height, riverStarts.data(), riverEnds.data(), rivers, maxBranches);

	std::vector<TVector2> positions(static_cast<std::size_t>(std::max(mountains, 0)), TVector2(0.0f, 0.0f));
	std::vector<float> sizes(positions.size());
	if (mountains > 0)
	{
		float* sizeData = sizes.data();
		CalcMountainInfo(width, height, positions.data(), sizeData, mountains, maxMountainSize, minFreeLand,
		                 maxFreeLand);
	}

	AddHills(width, height, hillHeight, beachHeight, falloff, riverStarts.data(), riverEnds.data(),
	         static_cast<unsigned int>(riverStarts.size()));
	TranslateHeight(-waterHeight);
	for (std::size_t i = 0; i < positions.size(); ++i)
	{
		const float size = sizes[i];
		CreateMountain(MOUNTAIN_PEAKS, Truncate(positions[i](0) - size), Truncate(positions[i](1) - size),
		               Truncate(2.0f * size), static_cast<float>(mountainHeight) / static_cast<float>(maxMountainSize),
		               1.0f, true, true);
	}
	AddDeepOcean(width, height, -waterHeight);

	AverageWithoutEdgeCase(3);
	// The scratch pad has the heights from before.
	const int right = m_sWidth - 1;
	const int bottom = m_sHeight - 1;
	for (int y = 0; y < m_sHeight; ++y)
	{
		m_ppfHeights[0][y] = m_ppfScratch[0][y];
		m_ppfHeights[right][y] = m_ppfScratch[right][y];
	}
	for (int x = 0; x < m_sWidth; ++x)
	{
		m_ppfHeights[x][0] = m_ppfScratch[x][0];
		m_ppfHeights[x][bottom] = m_ppfScratch[x][bottom];
	}
}

void ASimJPHeightFieldGeneration::CreatePreviewIsland(unsigned int worldWidth, unsigned int worldHeight,
                                                      unsigned int seed, float beachHeight, float falloff,
                                                      float roundness, float hillHeight, int mountains,
                                                      int maxMountainSize, int mountainHeight, int rivers,
                                                      int maxBranches, float minFreeLand, float maxFreeLand,
                                                      float waterHeight)
{
	m_uiSeed = seed;
	m_oRand.SetSeed(seed);
	CreateIslandShape(worldWidth, worldHeight, roundness,
	                  m_oRand.GetInt(2) != 0 ? ISLAND_SHAPE_SQUARE : ISLAND_SHAPE_ROUND);
	SetEdgesZero(2, 4);

	std::vector<TVector2> riverStarts(static_cast<std::size_t>(std::max(rivers, 0)));
	std::vector<TVector2> riverEnds(riverStarts.size());
	if (rivers > 0)
		CreateRivers(worldWidth, worldHeight, riverStarts.data(), riverEnds.data(), rivers, maxBranches);

	std::vector<TVector2> positions(static_cast<std::size_t>(std::max(mountains, 0)), TVector2(0.0f, 0.0f));
	std::vector<float> sizes(positions.size());
	if (mountains > 0)
	{
		float* sizeData = sizes.data();
		CalcMountainInfo(worldWidth, worldHeight, positions.data(), sizeData, mountains, maxMountainSize, minFreeLand,
		                 maxFreeLand);
	}

	const float scaleX = GetWorldScale(m_sWidth, worldWidth);
	const float scaleY = GetWorldScale(m_sHeight, worldHeight);
	const float scale = (scaleY + scaleX) * 0.5f;
	for (std::vector<TVector2>* points : {&riverStarts, &riverEnds})
	{
		for (TVector2& point : *points)
			point.Set(point(0) * scaleX, point(1) * scaleY);
	}
	AddHills(worldWidth, worldHeight, hillHeight, beachHeight, falloff, riverStarts.data(), riverEnds.data(),
	         static_cast<unsigned int>(riverStarts.size()));
	TranslateHeight(-waterHeight);
	const float steepness = static_cast<float>(mountainHeight) * scale / (scale * static_cast<float>(maxMountainSize));
	for (std::size_t i = 0; i < positions.size(); ++i)
	{
		const float size = sizes[i];
		CreateMountain(MOUNTAIN_PEAKS, Truncate((positions[i](0) - size) * scaleX),
		               Truncate((positions[i](1) - size) * scaleY), Truncate(2.0f * size * scale), steepness,
		               0.7f / scale, false, true);
	}
	AddDeepOcean(worldWidth, worldHeight, -waterHeight);
}

// The island of the film, from pictures of its shape and of the distance to the coast.
void ASimJPHeightFieldGeneration::CreateIslaNublar()
{
	m_uiSeed = NUBLAR_SEED;
	m_oRand.SetSeed(NUBLAR_SEED);
	EnableScratchPad();
	bool isLoaded = false;
	if (LoadPPM(TCString("Data\\nu_shhm.ppm"), false))
	{
		SwapBuffers();
		isLoaded = LoadPPM(TCString("Data\\nu_shsp.ppm"), false);
		SwapBuffers();
	}
	if (!isLoaded)
	{
		SetAllZero();
		return;
	}

	constexpr std::size_t RIVERS = 3;
	TVector2 starts[RIVERS] = {TVector2(580.0f, 55.0f), TVector2(465.0f, 456.0f), TVector2(465.0f, 456.0f)};
	TVector2 ends[RIVERS] = {TVector2(465.0f, 456.0f), TVector2(720.0f, 535.0f), TVector2(680.0f, 763.0f)};
	const auto width = static_cast<float>(m_sWidth);
	for (std::size_t i = 0; i < RIVERS; ++i)
	{
		const float size = GetRiverSize(GetLength(ends[i](0) - starts[i](0), ends[i](1) - starts[i](1)), width) * 80.0f;
		ASimJPRiverGeneration river(Truncate(size), size, starts[i](0), starts[i](1), ends[i](0), ends[i](1), 0.0f,
		                            0.0f, static_cast<float>(m_sWidth - 1), static_cast<float>(m_sHeight - 1));
		ConvertToHeightField(&river, true, 1.0f, 1.0f);
	}
	const auto worldWidth = static_cast<unsigned int>(m_sWidth);
	const auto worldHeight = static_cast<unsigned int>(m_sHeight);
	AddHills(worldWidth, worldHeight, ASimJPHeightField::sm_fDefaultHillHeight,
	         ASimJPHeightField::sm_fDefaultBeachHeight, ASimJPHeightField::sm_fDefaultFalloff, starts, ends, RIVERS);
	TranslateHeight(-ASimJPHeightField::sm_fDefaultWaterHeight);
	AddDeepOcean(worldWidth, worldHeight, -ASimJPHeightField::sm_fDefaultWaterHeight);
	Average(3);

	for (int x = 0; x < m_sWidth; ++x)
		std::reverse(m_ppfHeights[x], m_ppfHeights[x] + m_sHeight);
}

// 1 for land and 0 for the sea; the scratch pad gets higher values further inland.
void ASimJPHeightFieldGeneration::CreateIslandShape(unsigned int worldWidth, unsigned int worldHeight, float roundness,
                                                    GENERATION_ISLAND_SHAPE shape)
{
	EnableScratchPad(); // the original needs it to exist
	const float scaleX = GetWorldScale(m_sWidth, worldWidth);
	const float scaleY = GetWorldScale(m_sHeight, worldHeight);
	const float detailX = static_cast<float>(m_sWidth) * 0.0005f * scaleX;
	const float detailY = static_cast<float>(m_sHeight) * 0.0005f * scaleY;
	APerlinNoise coast(m_uiSeed);
	APerlinNoise coastDetail(m_uiSeed);
	coast.InitializePerlinNoise(1, 12.0f, 0.3f, 0.0f, 0.0f, detailX, detailY, scaleX * 2000.0f, scaleY * 2000.0f);
	coastDetail.InitializePerlinNoise(1, 100.0f, 0.3f, 0.0f, 0.0f, detailX, detailY, scaleX * 2000.0f,
	                                  scaleY * 2000.0f);

	const auto centerX = static_cast<float>(m_sWidth >> 1);
	const auto centerY = static_cast<float>(m_sHeight >> 1);
	const float radius = centerX * 0.9f;
	const float scale = 1.0f / radius;
	const float offset = 0.033333335f * roundness;
	ForEachCell(m_sWidth, m_sHeight,
	            [&](int column, int row)
	            {
		            const auto x = static_cast<float>(column);
		            const auto y = static_cast<float>(row);
		            const float fromCenterX = std::fabs(centerX - x);
		            const float fromCenterY = std::fabs(centerY - y);
		            const float distance = shape == ISLAND_SHAPE_SQUARE ? std::max(fromCenterX, fromCenterY)
		                                                                : GetLength(fromCenterX, fromCenterY);
		            float outside = 1.0f;
		            if (distance < radius)
		            {
			            // In the middle of the island the original kernel's result is not a number, which counts as 0.
			            const float power = TMath::ApproxPow(distance * scale, roundness);
			            outside = power > 0.0f ? power : 0.0f;
		            }
		            outside = (outside + offset) * 1.4f;
		            outside += coast.GetPerlinNoise(x, y);

		            float land = 0.0f;
		            if (outside < 0.95f)
			            land = 1.0f;
		            else if (outside < 1.1f)
			            land = 0.15f * coastDetail.GetPerlinNoise(x, y) + outside < 1.0f ? 1.0f : 0.0f;
		            m_ppfHeights[column][row] = land;
		            m_ppfScratch[column][row] = outside < 1.0f ? 1.0f - outside : 0.0f;
	            });
}

// Rivers that don't cross; up to `maxBranches` start at an earlier one. `starts` and `ends` get
// (0, 0) for a river without a place.
void ASimJPHeightFieldGeneration::CreateRivers(unsigned int worldWidth, unsigned int worldHeight, TVector2* starts,
                                               TVector2* ends, int count, int maxBranches)
{
	RiverPlacement placement(m_oRand, static_cast<int>(worldWidth), static_cast<int>(worldHeight));
	const auto lastX = static_cast<float>(placement.GetLastX());
	const auto lastY = static_cast<float>(placement.GetLastY());
	std::vector<std::unique_ptr<ASimJPRiverGeneration>> rivers(static_cast<std::size_t>(std::max(count, 0)));
	int branches = 0;
	RiverEnds ends0; // of the current river; a branch keeps the start it was given
	for (int i = 0; i < count; ++i)
	{
		std::unique_ptr<ASimJPRiverGeneration>& river = rivers[static_cast<std::size_t>(i)];
		const bool isBranch = i > 0 && branches < maxBranches;
		if (isBranch)
		{
			std::size_t main;
			do
				main = static_cast<std::size_t>(m_oRand.GetInt(i));
			while (rivers[main] == nullptr);
			const float position = 0.5f * m_oRand.GetFloat() + 0.25f;
			float x;
			float y;
			rivers[main]->GetPoint(Truncate(position * static_cast<float>(rivers[main]->GetNoOfPoints())), x, y);
			ends0.start = {Truncate(x), Truncate(y)};
		}

		for (int attempt = 0; attempt < 100 && river == nullptr; ++attempt)
		{
			float distance = 0.0f;
			for (int tries = 0; tries < 25 && distance < 30.0f; ++tries)
			{
				if (isBranch)
					placement.PlaceBranch(ends0);
				else
					placement.PlaceRiver(ends0, i == 0);
				distance = 100.0f;
				for (int other = 0; other < i; ++other)
					distance = placement.GetDistance(ends0, starts[other], ends[other], distance);
			}
			const bool crosses = std::any_of(rivers.begin(), rivers.begin() + i, [&ends0](const auto& other)
			                                 { return other != nullptr && Crosses(ends0, *other); });
			if (crosses)
				continue;
			const TVector2 start = ends0.start.GetVector();
			const TVector2 end = ends0.end.GetVector();
			const float size =
			    GetRiverSize(GetLength(end(0) - start(0), end(1) - start(1)), static_cast<float>(worldWidth));
			river =
			    std::make_unique<ASimJPRiverGeneration>(Truncate(80.0f * size), size * (isBranch ? 56.0f : 80.0f),
			                                            start(0), start(1), end(0), end(1), 0.0f, 0.0f, lastX, lastY);
		}

		if (river == nullptr)
		{
			starts[i].Set(0.0f, 0.0f);
			ends[i].Set(0.0f, 0.0f);
			continue;
		}
		if (isBranch)
			++branches;
		ConvertToHeightField(river.get(), true, GetWorldScale(m_sWidth, worldWidth),
		                     GetWorldScale(m_sHeight, worldHeight));
		starts[i] = ends0.start.GetVector();
		ends[i] = ends0.end.GetVector();
	}
}

// Follows the line from `start` to `end` over land and finds where it meets a river, at least 200
// away from where it began.
bool ASimJPHeightFieldGeneration::GetNewRiverPositions(unsigned int worldWidth, unsigned int worldHeight,
                                                       TVector2& start, TVector2& end, bool started)
{
	const float scaleX = GetWorldScale(m_sWidth, worldWidth);
	const float scaleY = GetWorldScale(m_sHeight, worldHeight);
	TVector2 direction = end - start;
	const float length = direction.Magnitude();
	if (length < 30.0f)
		return false;
	direction.Divide(length);
	direction.Multiply(1.0f / std::max(std::fabs(direction(0)), std::fabs(direction(1))));

	// The original reads outside the field here.
	const auto isInside = [&](const TVector2& point)
	{
		return point(0) >= 0.0f && point(1) >= 0.0f && point(0) * scaleX < static_cast<float>(m_sWidth) &&
		       point(1) * scaleY < static_cast<float>(m_sHeight);
	};
	const auto getHeight = [&](const TVector2& point)
	{ return m_ppfHeights[Truncate(point(0) * scaleX)][Truncate(point(1) * scaleY)]; };

	TVector2 first = start;
	for (int i = started ? 15 : 0; static_cast<float>(i) < length; ++i)
	{
		const TVector2 point = start + direction * static_cast<float>(i);
		if (!isInside(point))
			continue;
		const float height = getHeight(point);
		if (!started)
		{
			if (height > 0.2f)
			{
				first = point;
				started = true;
			}
			continue;
		}
		if (height >= 0.1f)
			continue;
		// Is there land again soon?
		int width = 0;
		bool hasLand = false;
		for (; width < 30; width += 4)
		{
			const TVector2 next = point + direction * static_cast<float>(width);
			if (!isInside(next))
				break;
			hasLand = getHeight(next) > 0.5f;
			if (hasLand)
				break;
		}
		if (hasLand)
		{
			i += width;
			continue;
		}
		if ((point - first).Magnitude() < 200.0f)
			return false;
		start = first;
		end = point;
		return true;
	}
	return false;
}

// Gives the land its height: low at the coast and along rivers. `falloff` has no effect.
void ASimJPHeightFieldGeneration::AddHills(unsigned int worldWidth, unsigned int worldHeight, float hillHeight,
                                           float beachHeight, float, TVector2* riverStarts, TVector2* riverEnds,
                                           unsigned int rivers)
{
	EnableScratchPad();
	const float scaleX = GetWorldScale(m_sWidth, worldWidth);
	const float scaleY = GetWorldScale(m_sHeight, worldHeight);
	APerlinNoise noise(m_uiSeed);
	noise.InitializePerlinNoise(1, 33.4f, 0.01f, 0.0f, 0.0f, static_cast<float>(m_sWidth) * 0.0005f * scaleX,
	                            static_cast<float>(m_sHeight) * 0.0005f * scaleY, scaleX * 2000.0f, scaleY * 2000.0f);

	struct River
	{
		TVector2 direction;
		float invLengthSq;
	};
	std::vector<River> lines(rivers);
	for (unsigned int i = 0; i < rivers; ++i)
	{
		lines[i].direction = riverEnds[i] - riverStarts[i];
		lines[i].invLengthSq = 1.0f / lines[i].direction.MagnitudeSq();
	}

	const float inland = 0.714285f * hillHeight;
	const auto halfWidth = static_cast<float>(m_sWidth >> 1);
	const float invHalfWidth = 1.0f / halfWidth;
	const auto getRiverDistanceSq = [&](const TVector2& point)
	{
		float nearest = 10000000.0f;
		for (unsigned int i = 0; i < rivers; ++i)
		{
			const TVector2 fromStart = point - riverStarts[i];
			const TVector2& direction = lines[i].direction;
			const float t = (fromStart(0) * direction(0) + fromStart(1) * direction(1)) * lines[i].invLengthSq;
			if (!(t >= -0.1f && t <= 1.1f))
				continue;
			float distance = (direction * t + riverStarts[i] - point).MagnitudeSq();
			if (t < 0.0f)
				distance = -100000.0f * t + distance;
			else if (t > 1.0f)
				distance = (t - 1.0f) * 100000.0f + distance;
			nearest = std::min(nearest, distance);
		}
		return nearest;
	};
	ForEachCell(m_sWidth, m_sHeight,
	            [&](int x, int y)
	            {
		            float& height = m_ppfHeights[x][y];
		            if (height <= 0.1f)
			            return;
		            if (height < 0.2f)
		            {
			            height = 0.0f;
			            return;
		            }
		            const TVector2 point(static_cast<float>(x), static_cast<float>(y));
		            float distance = m_ppfScratch[x][y];
		            const float riverDistanceSq = getRiverDistanceSq(point);
		            const float scaled = halfWidth * distance;
		            if (scaled * scaled >= riverDistanceSq)
			            distance = invHalfWidth * std::sqrt(riverDistanceSq);
		            const float hill = distance >= 0.5f ? inland : (distance + 0.4f) * 1.1111112f * inland;
		            const float total = hill + beachHeight + noise.GetPerlinNoise(point(0), point(1)) * hill;
		            height = height >= 1.0f ? total : total * height;
	            });
}

// Lets the ground fall away from the coast, down to a sea floor with random hills. That noise has a
// new seed each time, so the sea floor is never the same.
void ASimJPHeightFieldGeneration::AddDeepOcean(unsigned int worldWidth, unsigned int worldHeight, float seaLevel)
{
	EnableScratchPad();
	const float worldScale = (static_cast<float>(worldHeight) / static_cast<float>(m_sHeight) +
	                          static_cast<float>(worldWidth) / static_cast<float>(m_sWidth)) *
	                         0.5f;
	const float slope = worldScale * -0.035f;
	const float diagonalSlope = 1.414f * slope;
	const int maxDistance = Truncate(-5.33333f / slope);
	APerlinNoise noise(0);
	noise.InitializePerlinNoise(1, 256.0f, 0.2f, 0.0f, 0.0f, static_cast<float>(m_sWidth) * 0.0005f,
	                            static_cast<float>(m_sHeight) * 0.0005f, 2000.0f, 2000.0f);

	for (int x = 0; x < m_sWidth; ++x)
	{
		const auto isLand = [&](int landX, int landY)
		{
			// Quirk `island-first-row`: the original never takes land in the first row into account here.
			return landY > 0 && landY < m_sHeight && m_ppfHeights[landX][landY] > seaLevel;
		};
		// The depth from the distance to the nearest land, only every other distance and direction.
		int distance = 1;
		for (int y = 0; y < m_sHeight; ++y)
		{
			const float height = m_ppfHeights[x][y];
			if (y == m_sHeight >> 1)
				distance = 1;
			if (height > seaLevel)
			{
				m_ppfScratch[x][y] = height;
				continue;
			}
			// Neighbours have similar distances.
			distance = std::max(distance - 5, 1);
			float depth = 0.0f;
			for (;; distance += 2)
			{
				depth = static_cast<float>(distance) * slope;
				if (distance > maxDistance || isLand(x, y - distance) || isLand(x, y + distance))
					break;
				const auto findInColumn = [&](int column)
				{
					if (column < 0 || column >= m_sWidth)
						return false;
					if (m_ppfHeights[column][y] > seaLevel)
						return true;
					if (!isLand(column, y - distance) && !isLand(column, y + distance))
						return false;
					depth = static_cast<float>(distance) * diagonalSlope;
					return true;
				};
				if (findInColumn(x + distance) || findInColumn(x - distance))
					break;
			}
			if (depth < -3.83333f)
			{
				const float floor = 1.5f * noise.GetPerlinNoise(static_cast<float>(x), static_cast<float>(y)) + -4.5f;
				depth = std::max(depth, floor);
			}
			m_ppfScratch[x][y] = depth + height;
		}
	}
	SwapBuffers();

	const float edgeSlope = worldScale * 0.2f;
	const int right = m_sWidth - 1;
	const int bottom = m_sHeight - 1;
	for (int x = 0; x < m_sWidth; ++x)
		LowerEdge(m_sHeight, edgeSlope, [&](int i) -> float& { return m_ppfHeights[x][i]; });
	for (int x = 0; x < m_sWidth; ++x)
		LowerEdge(m_sHeight, edgeSlope, [&](int i) -> float& { return m_ppfHeights[x][bottom - i]; });
	for (int y = 0; y < m_sHeight; ++y)
		LowerEdge(m_sWidth, edgeSlope, [&](int i) -> float& { return m_ppfHeights[i][y]; });
	for (int y = 0; y < m_sHeight; ++y)
		LowerEdge(m_sWidth, edgeSlope, [&](int i) -> float& { return m_ppfHeights[right - i][y]; });
}

void ASimJPHeightFieldGeneration::CreateCircle(unsigned int width, unsigned int height, bool filled)
{
	SetAllZero();
	const auto radiusX = static_cast<int>((width - 1) >> 1);
	const auto radiusY = static_cast<int>((height - 1) >> 1);
	const float step = TMath::PI / (static_cast<float>(m_sWidth) * 1.8625f);
	const auto project = [](double direction, int radius)
	{ return static_cast<int>(static_cast<float>(direction * radius)); };
	for (float angle = 0.0f; angle < TMath::PI * 2.0f; angle += step)
	{
		const int x = project(std::cos(static_cast<double>(angle)), radiusX) + ((m_sWidth - 1) >> 1);
		const int y = project(std::sin(static_cast<double>(angle)), radiusY) + ((m_sHeight - 1) >> 1);
		if (x >= 0 && x < m_sWidth && y >= 0 && y < m_sHeight)
			m_ppfHeights[x][y] = 1.0f;
	}
	if (!filled)
		return;
	for (int y = 0; y < m_sHeight; ++y)
	{
		// From the end of the left outline to the start of the right one.
		int x = 0;
		while (x < m_sWidth && m_ppfHeights[x][y] != 1.0f)
			++x;
		while (x < m_sWidth && m_ppfHeights[x][y] == 1.0f)
			++x;
		if (x >= radiusX)
			continue;
		for (; x < m_sWidth && m_ppfHeights[x][y] != 1.0f; ++x)
			m_ppfHeights[x][y] = 1.0f;
	}
}

// Cuts a river into the land: 0 in the middle, rising to the sides. Rivers are wider near the edges.
void ASimJPHeightFieldGeneration::ConvertToHeightField(ASimJPRiverGeneration* river, bool thick, float scaleX,
                                                       float scaleY)
{
	EnableScratchPad();
	const float scale = (scaleY + scaleX) * 0.5f;
	const float minWidth = scale * 5.5f;
	const float maxWidth = 14.0f * scale;
	const float invRadius = 1.0f / static_cast<float>((m_sHeight + m_sWidth) >> 1);
	const auto limit = [](float value, float valueScale, int size)
	{
		value = std::max(value, 0.0f) * valueScale;
		return value >= static_cast<float>(size) ? static_cast<float>(size - 1) : value;
	};
	const auto carve = [&](float centerX, float centerY)
	{
		const int left = std::max(Truncate(centerX - maxWidth), 0);
		const int right = LimitEnd(Truncate(centerX + maxWidth), m_sWidth);
		const int top = std::max(Truncate(centerY - maxWidth), 0);
		const int bottom = LimitEnd(Truncate(centerY + maxWidth), m_sHeight);
		for (int x = left; x < right; ++x)
		{
			const auto fromMiddleX = static_cast<float>(std::abs((m_sWidth >> 1) - x));
			const float distanceX = std::fabs(static_cast<float>(x) - centerX);
			for (int y = top; y < bottom; ++y)
			{
				const auto fromMiddleY = static_cast<float>(std::abs(y - (m_sHeight >> 1)));
				const auto distanceY = static_cast<float>(std::abs(y - Truncate(centerY)));
				const float width = std::max((fromMiddleY + fromMiddleX) * maxWidth * invRadius, minWidth);
				const float inside = width - std::max(distanceX, distanceY);
				if (inside <= 0.0f)
					continue;
				float height = 1.0f - inside * (1.0f / width);
				height *= height;
				if (height >= m_ppfHeights[x][y])
					continue;
				m_ppfHeights[x][y] = TMath::Gain(0.8f, height);
				m_ppfScratch[x][y] = RIVER_MARK;
			}
		}
	};

	for (int i = 0; i < river->GetNoOfPoints() - 1; ++i)
	{
		TVector2 from;
		TVector2 to;
		river->GetPoint(i, from(0), from(1));
		river->GetPoint(i + 1, to(0), to(1));
		from.Set(limit(from(0), scaleX, m_sWidth), limit(from(1), scaleY, m_sHeight));
		to.Set(limit(to(0), scaleX, m_sWidth), limit(to(1), scaleY, m_sHeight));
		const float length = std::max(std::fabs(to(0) - from(0)), std::fabs(to(1) - from(1)));
		const float step = length > 1.0f ? 1.0f / length : 1.0f;
		for (float t = 0.0f; t <= 1.0f; t += step)
		{
			const float x = to(0) * t + from(0) * (1.0f - t);
			const float y = to(1) * t + from(1) * (1.0f - t);
			if (thick)
			{
				carve(x, y);
				continue;
			}
			m_ppfHeights[Truncate(x)][Truncate(y)] = 0.5f;
			m_ppfScratch[Truncate(x)][Truncate(y)] = 1.0f;
		}
	}
}

float ASimJPHeightFieldGeneration::CalcPercentageLand(float minHeight)
{
	int count = 0;
	ForEachCell(m_sWidth, m_sHeight, [&](int x, int y) { count += m_ppfHeights[x][y] > minHeight ? 1 : 0; });
	return 1.0f / static_cast<float>(m_iHeights) * static_cast<float>(count);
}

// Not in the water, not too high and not too steep.
bool ASimJPHeightFieldGeneration::IsBuildableArea(unsigned int x, unsigned int y)
{
	const float height = m_ppfHeights[x][y];
	if (height <= 0.0f)
		return false;
	float difficulty = height > 10.0f ? -10.0f + height : 0.0f;
	if (static_cast<int>(x) < m_sWidth - 1)
		difficulty = std::fabs(height - m_ppfHeights[x + 1][y]) + difficulty;
	if (static_cast<int>(y) < m_sHeight - 1)
		difficulty = std::fabs(height - m_ppfHeights[x][y + 1]) + difficulty;
	return difficulty * 0.5f <= 1.5f;
}
