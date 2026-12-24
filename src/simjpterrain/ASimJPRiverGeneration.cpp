#include "simjpterrain/ASimJPRiverGeneration.h"

#include "simjpterrain/ASimJPHeightFieldGeneration.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

using namespace Toshi;

ASimJPRiverGeneration::ASimJPRiverGeneration(int points, float curviness, float startX, float startY, float endX,
                                             float endY, float minX, float minY, float maxX, float maxY)
    : ASimJPRiverGeneration(points)
{
	Calc(curviness, startX, startY, endX, endY, minX, minY, maxX, maxY);
}

// A river has at least its two ends; the original writes outside the array with fewer points.
ASimJPRiverGeneration::ASimJPRiverGeneration(int points)
    : m_pPoints(new Point[static_cast<std::size_t>(std::max(points, 2))]()), m_fCurviness(1.0f),
      m_iPoints(std::max(points, 2)), m_fInvPoints(1.0f / static_cast<float>(m_iPoints)), m_fMinX(0.0f), m_fMinY(0.0f),
      m_fMaxX(1.0f), m_fMaxY(1.0f)
{
}

ASimJPRiverGeneration::~ASimJPRiverGeneration()
{
	delete[] m_pPoints;
}

// The original shares the points between the copies, so that they are freed twice.
ASimJPRiverGeneration& ASimJPRiverGeneration::operator=(const ASimJPRiverGeneration& other)
{
	if (this == &other)
		return *this;
	delete[] m_pPoints;
	m_pPoints = new Point[static_cast<std::size_t>(other.m_iPoints)];
	std::copy_n(other.m_pPoints, other.m_iPoints, m_pPoints);
	m_fCurviness = other.m_fCurviness;
	m_iPoints = other.m_iPoints;
	m_fInvPoints = other.m_fInvPoints;
	m_fMinX = other.m_fMinX;
	m_fMinY = other.m_fMinY;
	m_fMaxX = other.m_fMaxX;
	m_fMaxY = other.m_fMaxY;
	return *this;
}

void ASimJPRiverGeneration::Calc(float curviness, float startX, float startY, float endX, float endY, float minX,
                                 float minY, float maxX, float maxY)
{
	m_fMinX = minX;
	m_fMinY = minY;
	m_fMaxX = maxX;
	m_fMaxY = maxY;
	CreateRiver(curviness, startX, startY, endX, endY);
}

ASimJPHeightFieldGeneration* ASimJPRiverGeneration::ConvertToHeightField(int width, int height, bool thick)
{
	auto* field = new ASimJPHeightFieldGeneration(width, height);
	const auto limit = [](float value, int size)
	{
		value = std::max(value, 0.0f);
		return value >= static_cast<float>(size) ? static_cast<float>(size - 1) : value;
	};
	for (int i = 0; i < m_iPoints - 1; ++i)
	{
		const Point from = {limit(m_pPoints[i].x, width), limit(m_pPoints[i].y, height)};
		const Point to = {limit(m_pPoints[i + 1].x, width), limit(m_pPoints[i + 1].y, height)};
		const float length = std::max(std::fabs(to.x - from.x), std::fabs(to.y - from.y));
		const float step = length > 1.0f ? 1.0f / length : 1.0f;
		for (float t = 0.0f; t <= 1.0f; t += step)
		{
			const float x = to.x * (1.0f - t) + from.x * t;
			const float y = (1.0f - t) * to.y + from.y * t;
			field->SetData(static_cast<int>(x), static_cast<int>(y), 1.0f);
		}
	}
	if (thick)
		field->Thicken(0.9f, 5, THICKEN_MORE_AT_EDGES, 0);
	return field;
}

void ASimJPRiverGeneration::CreateRiver(float curviness, float startX, float startY, float endX, float endY)
{
	m_fCurviness = curviness;
	m_pPoints[0] = {startX, startY};
	m_pPoints[m_iPoints - 1] = {endX, endY};
	Split(0, m_iPoints - 1);
}

void ASimJPRiverGeneration::Split(int first, int last)
{
	while (last - first > 1)
	{
		const int middle = ((last - first) >> 1) + first;
		const float range = static_cast<float>(last - first) * m_fInvPoints * m_fCurviness;
		const Point& from = m_pPoints[first];
		const Point& to = m_pPoints[last];
		const float moveX = range * ASimJPHeightFieldGeneration::m_oRand.GetFloat2();
		const float moveY = range * ASimJPHeightFieldGeneration::m_oRand.GetFloat2();
		const float x = (from.x + to.x) * 0.5f + moveX;
		const float y = (from.y + to.y) * 0.5f + moveY;
		m_pPoints[middle].x = std::min(std::max(x, m_fMinX), m_fMaxX);
		m_pPoints[middle].y = std::min(std::max(y, m_fMinY), m_fMaxY);
		Split(first, middle);
		first = middle;
	}
}

int ASimJPRiverGeneration::GetNoOfPoints()
{
	return m_iPoints;
}

void ASimJPRiverGeneration::GetPoint(int index, float& x, float& y)
{
	x = m_pPoints[index].x;
	y = m_pPoints[index].y;
}
