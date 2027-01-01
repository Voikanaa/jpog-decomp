#include "game/WallPark.h"

#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(TestWall, TestUnit)

void TestWall::BreakWall(const TVector3& position, const TVector3& direction)
{
	++m_iTimesBroken;
	m_vBreaker = position;
	m_vBreakDirection = direction;
}
