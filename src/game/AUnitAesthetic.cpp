#include "game/AUnitAesthetic.h"

#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AUnitAesthetic, AVisibleUnit)

AUnitAesthetic::AUnitAesthetic() = default;

AUnitAesthetic::~AUnitAesthetic() = default;

void AUnitAesthetic::UnitHasExitedBuilding(AUnit&, LeaveBuildingReason)
{
}
