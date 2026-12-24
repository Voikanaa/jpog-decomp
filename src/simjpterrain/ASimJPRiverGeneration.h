#pragma once

#include "common/layout.h"

class ASimJPHeightFieldGeneration;

// The course of a random river: a line whose middle is moved again and again (SimJPTerrain.dll).
class ASimJPRiverGeneration
{
public:
	ASimJPRiverGeneration(int points, float curviness, float startX, float startY, float endX, float endY, float minX,
	                      float minY, float maxX, float maxY);
	explicit ASimJPRiverGeneration(int points);
	ASimJPRiverGeneration(const ASimJPRiverGeneration&) = delete;
	~ASimJPRiverGeneration();
	ASimJPRiverGeneration& operator=(const ASimJPRiverGeneration& other);

	void Calc(float curviness, float startX, float startY, float endX, float endY, float minX, float minY, float maxX,
	          float maxY);
	// A new field with 1 along the river, or a wide river if `thick`.
	ASimJPHeightFieldGeneration* ConvertToHeightField(int width, int height, bool thick);

	int GetNoOfPoints();
	void GetPoint(int index, float& x, float& y);

private:
	void CreateRiver(float curviness, float startX, float startY, float endX, float endY);
	// Places the points between two others.
	void Split(int first, int last);

	struct Point
	{
		float x;
		float y;
	};

	Point* m_pPoints;
	float m_fCurviness;
	int m_iPoints;
	float m_fInvPoints;
	float m_fMinX;
	float m_fMinY;
	float m_fMaxX;
	float m_fMaxY;
};

JPOG_ASSERT_SIZE(ASimJPRiverGeneration, 0x20);
