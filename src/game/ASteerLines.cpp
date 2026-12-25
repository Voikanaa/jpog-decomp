#include "game/ASteerLines.h"

#include <algorithm>
#include <cmath>

using Toshi::TVector2;

namespace
{

// What ASteerManager has in its cells: a point in the middle blocks the way, or the whole cell does.
constexpr int POINT = 0xFD;
constexpr int SOLID = 0xFE;

// Adds how far the line at `line`, which goes from `start` to `end`, pushes the circle. The centre is at `along` in its
// direction and at `across` in the other one.
bool PushFromLine(float start, float end, float line, float along, float across, float radius, float& push)
{
	constexpr float TOLERANCE = 0.0001f;
	if (along > radius + end || along < -radius + start)
		return false;

	// Past an end only its side can touch the line.
	float distance = 0.0f;
	if (along > end)
		distance = along - end;
	else if (along < start)
		distance = start - along;

	const bool isBehind = across > line;
	if (!isBehind && across >= line)
		return false;
	if (distance > TOLERANCE)
	{
		if (isBehind ? line <= -radius + across + TOLERANCE : line >= radius + across - TOLERANCE)
			return false;
		distance = radius - std::sqrt(radius * radius - distance * distance);
	}
	const float reach = radius - distance;
	if (isBehind)
	{
		if (line <= -reach + across + TOLERANCE)
			return false;
		push = reach + line - across + push;
	}
	else
	{
		if (line >= reach + across - TOLERANCE)
			return false;
		push = line - reach - across + push;
	}
	return true;
}

} // namespace

int jpog::PushFromLines(const ASteerLine* lines, int numLines, int numHorizontal, const TVector2& centre, float radius,
                        TVector2& push)
{
	int count = 0;
	for (int i = numLines - 1; i >= 0; --i)
	{
		const ASteerLine& line = lines[i];
		const bool isHorizontal = i < numHorizontal;
		// A point is in both groups. It only counts in the one where it is further away.
		if (line.m_bIsPoint)
		{
			const bool isFurtherInX = std::fabs(line.m_oStart.x - centre.x) > std::fabs(line.m_oStart.y - centre.y);
			if (isFurtherInX == isHorizontal)
				continue;
		}
		const bool isPushing =
		    isHorizontal
		        ? PushFromLine(line.m_oStart.x, line.m_oEnd.x, line.m_oStart.y, centre.x, centre.y, radius, push.y)
		        : PushFromLine(line.m_oStart.y, line.m_oEnd.y, line.m_oStart.x, centre.y, centre.x, radius, push.x);
		if (isPushing)
			++count;
	}
	return count;
}

void ASteerManager::ComputeLineDatabase(ASteerLine* const lines, unsigned int level, int left, int top, int right,
                                        int bottom, int& numLines, int& numHorizontal, int& numVertical)
{
	const float scale = m_fLandScale;
	const auto getCell = [&](int x, int z) -> int { return GetBytePassability(x, z, level); };
	// Behind the last cell, as that one.
	const auto isSolid = [&](int x, int z)
	{
		return getCell(std::min(x, static_cast<int>(m_uiLandSizeX) - 1),
		               std::min(z, static_cast<int>(m_uiLandSizeZ) - 1)) >= SOLID;
	};
	const auto getMiddle = [&](int x, int z)
	{ return TVector2((static_cast<float>(x) + 0.5f) * scale, (0.5f + static_cast<float>(z)) * scale); };

	int count = 0;
	bool isOpen;
	const auto closeLine = [&]
	{
		if (isOpen)
			++count;
		isOpen = false;
	};
	// From one point to the next in a row or column. Next to a solid cell, the line begins or ends at its edge.
	const auto addPoint = [&](int x, int z, bool isAlongX)
	{
		ASteerLine& line = lines[count];
		const int cell = getCell(x, z);
		float TVector2::* axis = isAlongX ? &TVector2::x : &TVector2::y;
		if (cell == POINT)
		{
			line.m_oEnd = getMiddle(x, z);
			if (isOpen)
			{
				line.m_bIsPoint = false;
				return;
			}
			isOpen = true;
			const int along = isAlongX ? x : z;
			line.m_bIsPoint = along > 0 && (isAlongX ? getCell(x - 1, z) : getCell(x, z - 1)) < SOLID;
			if (!line.m_bIsPoint)
				line.m_oEnd.*axis = static_cast<float>(along) * scale;
			line.m_oStart = line.m_oEnd;
		}
		else if (isOpen)
		{
			if (cell >= SOLID)
				line.m_oEnd.*axis = scale * 0.5f + line.m_oEnd.*axis;
			closeLine();
		}
	};
	// Between a solid cell and one that isn't. `start` and `end` are corners of the cells.
	const auto addEdge = [&](bool isEdge, const TVector2& start, const TVector2& end)
	{
		if (!isEdge)
		{
			closeLine();
			return;
		}
		if (!isOpen)
			lines[count] = {start, end, false};
		lines[count].m_oEnd = end;
		isOpen = true;
	};
	const auto getCorner = [&](int x, int z)
	{ return TVector2(static_cast<float>(x) * scale, static_cast<float>(z) * scale); };

	for (int z = top; z < bottom; ++z)
	{
		isOpen = false;
		for (int x = left - 1; x < right + 1; ++x)
			addPoint(x, z, true);
		closeLine();
	}
	for (int z = top - 1; z < bottom; ++z)
	{
		isOpen = false;
		for (int x = left; x < right; ++x)
			addEdge(isSolid(x, z) != isSolid(x, z + 1), getCorner(x, z + 1), getCorner(x + 1, z + 1));
		closeLine();
	}
	numHorizontal = count;

	for (int x = left; x < right; ++x)
	{
		isOpen = false;
		for (int z = top - 1; z < bottom + 1; ++z)
			addPoint(x, z, false);
		closeLine();
	}
	for (int x = left - 1; x < right; ++x)
	{
		isOpen = false;
		for (int z = top; z < bottom; ++z)
			addEdge(isSolid(x, z) != isSolid(x + 1, z), getCorner(x + 1, z), getCorner(x + 1, z + 1));
		closeLine();
	}
	numLines = count;
	numVertical = count - numHorizontal;
}
