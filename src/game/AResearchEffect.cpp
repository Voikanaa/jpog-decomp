#include "game/AResearchEffect.h"

#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_ABSTRACT_CLASS(AResearchEffect, TObject)
JPOG_DEFINE_ABSTRACT_CLASS(AAwardEffect, TObject)

AResearchEffect::AResearchEffect() = default;
AResearchEffect::~AResearchEffect() = default;

void AResearchEffect::OnApplyToUnit(AResearchItem*, AUnit*)
{
}

AAwardEffect::AAwardEffect() = default;
AAwardEffect::~AAwardEffect() = default;
