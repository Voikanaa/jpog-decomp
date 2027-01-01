#include "game/AMainTask.h"

#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TTask;

JPOG_DEFINE_CLASS(AMainTask, TTask)

AMainTask::AMainTask() = default;

AMainTask::~AMainTask() = default;

// Quirk `main-task-again`: creates itself again.
bool AMainTask::OnCreate()
{
	return Create();
}

bool AMainTask::OnUpdate(float deltaTime)
{
	m_fTime += deltaTime;
	return true;
}

void AMainTask::OnDestroy()
{
}

bool AMainTask::OnChildDying(const TTask*)
{
	return true;
}

void AMainTask::OnChildDied(const TClass&, const TTask*)
{
}
