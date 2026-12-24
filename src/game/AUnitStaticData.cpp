#include "game/AUnitStaticData.h"

#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_ABSTRACT_CLASS(AUnitStaticData, TObject)

AUnitStaticData::AUnitStaticData() = default;
AUnitStaticData::~AUnitStaticData() = default;

void AUnitStaticData::Initialise(const PProperties*)
{
}
