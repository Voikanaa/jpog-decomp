#include "game/AAdvisorSystem.h"

#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TTask;

JPOG_DEFINE_CLASS(AAdvisorSystem, TTask)

AAdvisorSystem::AAdvisorSystem() = default;
AAdvisorSystem::~AAdvisorSystem() = default;

bool AAdvisorSystem::OnCreate()
{
	return TTask::OnCreate();
}

void AAdvisorSystem::OnActivate()
{
	TTask::OnActivate();
}

void AAdvisorSystem::OnDeactivate()
{
	TTask::OnDeactivate();
}
