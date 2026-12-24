#pragma once

#include "common/layout.h"

namespace Toshi
{

// In pixels (TGuiInterface.dll).
class TGUIPoint
{
public:
	TGUIPoint();
	TGUIPoint(int x, int y);
	TGUIPoint(const TGUIPoint& other) = default;

	TGUIPoint& operator=(const TGUIPoint& other);
	TGUIPoint& operator+=(const TGUIPoint& other);
	TGUIPoint& operator-=(const TGUIPoint& other);

	int GetX() const;
	int GetY() const;
	void SetX(int x);
	void SetY(int y);
	void Set(int x, int y);

private:
	int m_iX = 0; // the original leaves it undefined
	int m_iY = 0;
};

JPOG_ASSERT_SIZE(TGUIPoint, 8);

} // namespace Toshi
