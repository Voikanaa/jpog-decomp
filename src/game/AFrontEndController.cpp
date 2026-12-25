#include "game/AFrontEndController.h"

#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TTask;

JPOG_DEFINE_CLASS(AFrontEndController, TTask)

AFrontEndController::AFrontEndController() = default;

AFrontEndController::~AFrontEndController() = default;

bool AFrontEndController::OnCreate()
{
	return TTask::OnCreate();
}

void AFrontEndController::OnDestroy()
{
	TTask::OnDestroy();
}
