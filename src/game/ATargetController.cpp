#include "game/ATargetController.h"

#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TTask;

JPOG_DEFINE_ABSTRACT_CLASS(ATargetController, TTask)

ATargetController::ATargetController() = default;
ATargetController::~ATargetController() = default;

bool ATargetController::Serialise(ASaveData&)
{
	return true;
}

bool ATargetController::Deserialise(ASaveData&)
{
	return true;
}
