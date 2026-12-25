#include "game/AVisRestComponent.h"

#include "game/AConstants.h"
#include "game/AVisitorTemptation.h"
#include "game/GameKernel.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS_WITH_VERSION(AVisRestComponent, AVisComponent, 0x10000)

AVisRestComponent::AVisRestComponent() = default;

AVisRestComponent::~AVisRestComponent() = default;

bool AVisRestComponent::IsPathExitUnlocked(const AUnit& unit, int)
{
	if (!unit.IsA(AVisitorInterface::m_sClass))
		return false;
	auto& visitor = const_cast<AVisitorInterface&>(static_cast<const AVisitorInterface&>(unit));
	visitor.ChangeVisitorDrive(AVisitorInterface::DRIVE_FATIGUE,
	                           AConstants::GetFloatConstant(AConstantTypes::VisRestDFatigue) *
	                               jpog::GetGameKernel()->GetScheduler()->GetCurrentTimeDelta(),
	                           AVisitorData::VTHOUGHTS_NONE);
	return visitor.GetVisitorDrive(AVisitorInterface::DRIVE_FATIGUE) <=
	       AConstants::GetFloatConstant(AConstantTypes::VisRestEndFatigue);
}

void AVisRestComponent::AffectTemptation(AVisitorTemptation& temptation)
{
	temptation.SetValueIfHigher(AVisitorTemptation::TYPE_REST, 1.0f);
}

AVisitorInterface::VisitorDrive AVisRestComponent::GetPrimaryVisitorDrive() const
{
	return AVisitorInterface::DRIVE_FATIGUE;
}
