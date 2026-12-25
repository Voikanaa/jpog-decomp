#include "game/AVisShelterComponent.h"

#include "game/ACommonBuildingComponent.h"
#include "game/AConstants.h"
#include "game/AParkManager.h"
#include "game/AUnitBuilding.h"
#include "game/AVisitorTemptation.h"
#include "game/GameKernel.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS_WITH_VERSION(AVisShelterComponent, AVisComponent, 0x10000)

AVisShelterComponent::AVisShelterComponent() = default;

AVisShelterComponent::~AVisShelterComponent() = default;

bool AVisShelterComponent::IsPathExitUnlocked(const AUnit& unit, int)
{
	if (unit.IsVisitor())
	{
		auto& visitor = const_cast<AVisitorInterface&>(static_cast<const AVisitorInterface&>(unit));
		visitor.ChangeVisitorDrive(AVisitorInterface::DRIVE_SECURITY,
		                           AConstants::GetFloatConstant(AConstantTypes::VisSafeDSec) *
		                               jpog::GetGameKernel()->GetScheduler()->GetCurrentTimeDelta(),
		                           AVisitorData::VTHOUGHTS_NONE);
		if (visitor.GetVisitorDrive(AVisitorInterface::DRIVE_SECURITY) <
		    AConstants::GetFloatConstant(AConstantTypes::VisSafeEndSec))
			return false;
	}
	return AParkManager::GetParkManager()->GetParkState() != AParkManager::PARK_EMERGENCY;
}

float AVisShelterComponent::GetPathExitDelay(const AUnit&, int)
{
	return 1.0f;
}

void AVisShelterComponent::UnitExitedPath(AUnit& unit, int)
{
	if (unit.IsVisitor() && !unit.IsDying() && !unit.IsUnitDead())
		static_cast<AVisitorInterface&>(unit).StopPanic();
}

void AVisShelterComponent::AffectTemptation(AVisitorTemptation& temptation)
{
	const bool isFull = GetOwnerBuilding()->GetCommonBuildingComponent()->IsFull();
	temptation.SetValueIfHigher(AVisitorTemptation::TYPE_SAFE, isFull ? 0.0f : 1.0f);
}

void AVisShelterComponent::VisitorAtBuildingEffect(AVisitorInterface*)
{
}

AVisitorInterface::VisitorDrive AVisShelterComponent::GetPrimaryVisitorDrive() const
{
	return AVisitorInterface::DRIVE_SECURITY;
}
