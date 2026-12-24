#include "game/AAnimationSystem.h"

#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TTask;

JPOG_DEFINE_ABSTRACT_CLASS(AAnimationSystem, TTask)

AAnimationSystem::AAnimationSystem() = default;
AAnimationSystem::~AAnimationSystem() = default;

// The original calls TTask::Create, which would call this function again.
bool AAnimationSystem::OnCreate()
{
	return TTask::OnCreate();
}

bool AAnimationSystem::OnUpdate(float)
{
	return true;
}

void AAnimationSystem::OnActivate()
{
}

void AAnimationSystem::OnDeactivate()
{
}

bool AAnimationSystem::LockLastPose(bool, AAnimationRef*, AModelInstanceData*)
{
	return false;
}

bool AAnimationSystem::GetLastLockedPose(AModelInstanceData*, Toshi::TCString&)
{
	return false;
}

bool AAnimationSystem::SetAnimTime(AModelInstanceData*, AAnimationRef&, float)
{
	return false;
}

float AAnimationSystem::GetAnimTime(AModelInstanceData*, AAnimationRef&)
{
	return -1.0f;
}

float AAnimationSystem::GetAnimMaxTime(AModelInstanceData*, AAnimationRef&)
{
	return -1.0f;
}

float AAnimationSystem::GetAnimMaxTime(AModelInstanceData*, unsigned int)
{
	return -1.0f;
}

void AAnimationSystem::GetTranslateDirect(AModelInstanceData*, Toshi::TVector3&)
{
}

void AAnimationSystem::GetFacingDirect(AModelInstanceData*, Toshi::TVector3&)
{
}

void AAnimationSystem::AttachUnit(AModelInstanceData*, AModelInstanceData*, ALocator*, ALocator*,
                                  const Toshi::TTransformObject*)
{
}

bool AAnimationSystem::DetachChildUnit(AModelInstanceData*, AModelInstanceData*)
{
	return true;
}

void AAnimationSystem::SetNoTransformAttachedUnit(AModelInstanceData*)
{
}

void AAnimationSystem::UpdateAttachments()
{
}

void AAnimationSystem::UpdateMaterial(AModelInstanceData*)
{
}

void AAnimationSystem::SetUpdateModel(AModelInstanceData*, bool)
{
}

const Toshi::TVector3& AAnimationSystem::GetRootNodeOffset(AModel*)
{
	return Toshi::TVector3::VEC_ZERO;
}

const Toshi::TVector3& AAnimationSystem::GetRootNodeRotOffset(AModel*)
{
	return Toshi::TVector3::VEC_ZERO;
}

bool AAnimationSystem::LoadKeyFrameLibrary(int)
{
	return false;
}

bool AAnimationSystem::UnLoadKeyFrameLibrary(int)
{
	return false;
}
