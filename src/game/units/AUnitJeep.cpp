#include "game/units/AUnitJeep.h"

#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AUnitJeep, AUnitVehicle)

AUnitJeep::AUnitJeep() = default;
AUnitJeep::~AUnitJeep() = default;

void AUnitJeep::GetSceneGraphType(bool& hasShadow, int& kind)
{
	hasShadow = true;
	kind = 0;
}
