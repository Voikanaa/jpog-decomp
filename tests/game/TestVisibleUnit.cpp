#include "game/TestVisibleUnit.h"

#include "game/AStationarySteer.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(TestVisibleUnit, AVisibleUnit)

TClass& TestVisibleUnit::GetSteerClass() const
{
	return AStationarySteer::m_sClass;
}
