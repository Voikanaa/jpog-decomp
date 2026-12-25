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

namespace
{

constexpr float MIN_MOVEMENT_SQ = 0.0001f; // less isn't a movement
constexpr float MIN_DISTANCE_SQ = 0.000001f;

// The movement of the circle, and what it hits first.
struct Sweep
{
	Sweep(TVector2& start, TVector2& target, float circleRadius) : from(start), to(target), radius(circleRadius)
	{
		movement = to - from;
		lengthSq = TVector2::DotProduct(movement, movement);
	}

	bool PushOut(const ASteerLine& line, float TVector2::* along, float TVector2::* across);
	bool HitLine(const ASteerLine& line, float TVector2::* along, float TVector2::* across, float side);
	void HitPoint(const TVector2& point, const TVector2& normalPoint);
	bool Collide(const ASteerLine& line, float TVector2::* along, float TVector2::* across, float side);

	TVector2& from;
	TVector2& to;
	const float radius;
	TVector2 movement;
	float lengthSq;
	float part = 1.0f; // of the movement until it hits something
	bool isHit = false;
	TVector2 stop = TVector2(0.0f, 0.0f); // where it is then
	TVector2 normal = TVector2(0.0f, 0.0f);
};

// If the circle is at the line already, moves it away and takes the direction to the line out of the movement. False if
// no movement is left.
bool Sweep::PushOut(const ASteerLine& line, float TVector2::* along, float TVector2::* across)
{
	const float position = line.m_oStart.*across;
	if (radius < std::fabs(from.*across - position))
		return true;

	const float side = from.*across >= position ? 1.0f : -1.0f;
	TVector2 away(0.0f, 0.0f);
	away.*across = side;
	if (from.*along >= line.m_oStart.*along && from.*along <= line.m_oEnd.*along)
	{
		from.*across = from.*across > position ? position + radius : position + -radius;
	}
	else
	{
		constexpr float MARGIN = 0.005f;
		const TVector2 fromStart = from - line.m_oStart;
		const TVector2 fromEnd = from - line.m_oEnd;
		const float startSq = TVector2::DotProduct(fromStart, fromStart);
		const float endSq = TVector2::DotProduct(fromEnd, fromEnd);
		const float radiusSq = radius * radius;
		const bool isAtStart = radiusSq >= startSq && (!line.m_bIsPoint || startSq < endSq);
		if (!isAtStart && radiusSq < endSq)
			return true;
		const float distanceSq = isAtStart ? startSq : endSq;
		if (distanceSq < MIN_DISTANCE_SQ)
		{
			from.*across = side * radius + position;
		}
		else
		{
			away = (isAtStart ? fromStart : fromEnd) * (1.0f / std::sqrt(distanceSq));
			from = (isAtStart ? line.m_oStart : line.m_oEnd) + away * (MARGIN + radius);
		}
	}

	movement = to - from;
	const float towards = TVector2::DotProduct(away, movement);
	if (towards < 0.0f)
	{
		movement = movement - away * towards;
		to = from + movement;
	}
	lengthSq = TVector2::DotProduct(movement, movement);
	if (lengthSq < MIN_MOVEMENT_SQ)
		return false;
	stop = from; // also if it has hit another line before, as in the original
	return true;
}

// Whether the circle touches the line between its ends. `side` is where it comes from.
bool Sweep::HitLine(const ASteerLine& line, float TVector2::* along, float TVector2::* across, float side)
{
	constexpr float MIN_APPROACH = 0.0001f;
	const float position = line.m_oStart.*across;
	const float approach = movement.*across * side; // negative
	if (-approach <= MIN_APPROACH || line.m_bIsPoint)
		return false;
	const float hitPart = (-((from.*across + -position) * side) + radius) / approach;
	if (hitPart <= 0.0f || hitPart >= 1.0f)
		return false;
	const float place = movement.*along * hitPart + from.*along;
	if (place <= line.m_oStart.*along || place >= line.m_oEnd.*along)
		return false;
	if (part > hitPart)
	{
		part = hitPart;
		isHit = true;
		stop = from + movement * hitPart;
		stop.*across = side * radius + position;
		normal.*along = 0.0f;
		normal.*across = side;
	}
	return true;
}

// Whether the circle touches an end of a line. `normalPoint` is where it is pushed away from, usually the same point.
void Sweep::HitPoint(const TVector2& point, const TVector2& normalPoint)
{
	const TVector2 distance = from - point;
	const float approach = TVector2::DotProduct(distance, movement); // negative
	const float space = -(radius * radius) + TVector2::DotProduct(distance, distance);
	const float discriminant = approach * approach + -(space * lengthSq);
	if ((approach > 0.0f && space >= 0.0f) || discriminant < 0.0f)
		return;
	const float root = std::sqrt(discriminant);
	const float scale = 1.0f / lengthSq;
	const float hitPart = space < 0.0f ? (root + -approach) * scale : (-approach + -root) * scale;
	if (hitPart <= 0.0f || part <= hitPart)
		return;
	part = hitPart;
	isHit = true;
	stop = from + movement * hitPart;
	normal = (stop - (approach > 0.0f ? normalPoint : point)) * (1.0f / radius);
}

// False if no movement is left.
bool Sweep::Collide(const ASteerLine& line, float TVector2::* along, float TVector2::* across, float side)
{
	const float before = (from.*across + -(line.m_oStart.*across)) * side;
	const float after = side * (-(line.m_oStart.*across) + to.*across);
	if (radius < std::fabs(before) && radius <= std::fabs(after) && after * before >= 0.0f)
		return true; // it stays on one side
	if (!PushOut(line, along, across))
		return false;
	if (HitLine(line, along, across, side))
		return true;
	HitPoint(line.m_oStart, line.m_oStart);
	if (!line.m_bIsPoint)
		HitPoint(line.m_oEnd, line.m_oStart); // the wrong end, as in the original
	return true;
}

} // namespace

void jpog::MoveAlongLines(TVector2& from, TVector2& to, const ASteerLine* lines, int numLines, int numHorizontal,
                          float radius, int maxSteps)
{
	for (int step = 0; step < maxSteps; ++step)
	{
		// A very short movement isn't done at all, as in the original.
		Sweep sweep(from, to, radius);
		if (sweep.lengthSq < MIN_MOVEMENT_SQ)
			return;

		// The lines in the order of the movement: those along x from top to bottom, then those along z.
		const auto collide = [&](int first, int end, float TVector2::* along, float TVector2::* across)
		{
			const bool isForwards = sweep.movement.*across > 0.0f;
			const float side = isForwards ? -1.0f : 1.0f;
			for (int i = 0; i < end - first; ++i)
			{
				const ASteerLine& line = lines[isForwards ? first + i : end - 1 - i];
				if (!sweep.Collide(line, along, across, side))
					return false;
			}
			return true;
		};
		if (!collide(0, numHorizontal, &TVector2::x, &TVector2::y) ||
		    !collide(numHorizontal, numLines, &TVector2::y, &TVector2::x))
			return;
		if (!sweep.isHit)
		{
			from = to;
			return;
		}
		from = sweep.stop;
		const TVector2 rest = to - sweep.stop;
		to = to - sweep.normal * TVector2::DotProduct(sweep.normal, rest);
	}
}

void ASteerManager::ComputeLineDatabase(ASteerLine* const lines, unsigned int level, int left, int top, int right,
                                        int bottom, int& numLines, int& numHorizontal, int& numVertical)
{
	const float scale = m_fLandScale;
	// Outside there is a wall. The original reads the last cell of the row before, which is one at the edge.
	const auto getCell = [&](int x, int z) -> int { return x < 0 || z < 0 ? POINT : GetBytePassability(x, z, level); };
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
