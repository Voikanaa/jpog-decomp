#include "game/AVisWasteComponent.h"

#include "game/ACommonBuildingComponent.h"
#include "game/AVisitorTemptation.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

namespace
{

enum PathCode // our names
{
	PATH_MALE_ONLY,
	PATH_FEMALE_ONLY,
	PATH_TOILET
};

constexpr float TOILET_TIME = 5.0f;

} // namespace

JPOG_DEFINE_CLASS_WITH_VERSION(AVisWasteComponent, AVisComponent, 0x10000)

AVisWasteComponent::AVisWasteComponent() = default;

AVisWasteComponent::~AVisWasteComponent() = default;

int AVisWasteComponent::GetPathCodeForName(const Toshi::TPCString& name)
{
	if (name.GetCString().CompareNoCase("MaleOnly", -1) == 0)
		return PATH_MALE_ONLY;
	if (name.GetCString().CompareNoCase("FemaleOnly", -1) == 0)
		return PATH_FEMALE_ONLY;
	if (name.GetCString().CompareNoCase("Toilet", -1) == 0)
		return PATH_TOILET;
	return -1;
}

bool AVisWasteComponent::IsPathAllowed(const AUnit& unit, int path)
{
	if (unit.IsA(AVisitorInterface::m_sClass))
	{
		const bool isMale = static_cast<const AVisitorInterface&>(unit).IsVisitorMale();
		if (path == PATH_MALE_ONLY)
			return isMale;
		if (path == PATH_FEMALE_ONLY)
			return !isMale;
	}
	return true;
}

float AVisWasteComponent::GetPathExitDelay(const AUnit&, int path)
{
	return path == PATH_TOILET ? TOILET_TIME : 0.0f;
}

void AVisWasteComponent::UnitExitedPath(AUnit& unit, int path)
{
	if (unit.IsDying() || !unit.IsVisitor() || path != PATH_TOILET)
		return;
	auto& visitor = static_cast<AVisitorInterface&>(unit);
	ChargeFee(visitor);
	AddVisitorDirtiness();
	GetCommonBuildingComponent()->AddSatChange(
	    visitor.VisitorAcceptsDriveBuildingAttraction(*this, AVisitorInterface::DRIVE_WASTE, 1.0f));
}

void AVisWasteComponent::AffectTemptation(AVisitorTemptation& temptation)
{
	temptation.SetValueIfHigher(AVisitorTemptation::TYPE_WASTE, CalculateTemptationValue());
}

AVisitorInterface::VisitorDrive AVisWasteComponent::GetPrimaryVisitorDrive() const
{
	return AVisitorInterface::DRIVE_WASTE;
}
