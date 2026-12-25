#include "game/ACleanerControllerList.h"

#include "game/AActualStaffController.h"
#include "game/ACommonBuildingComponent.h"
#include "game/ASteer.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitManager.h"
#include "game/AUnitStaff.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

const int ACleanerControllerList::s_ciMaxControllers = 10;

JPOG_DEFINE_CLASS(ACleanerControllerList, AActualStaffControllerList)

ACleanerControllerList::ACleanerControllerList() : AActualStaffControllerList(s_ciMaxControllers, true)
{
}

ACleanerControllerList::~ACleanerControllerList() = default;

int ACleanerControllerList::CalculateBasePriority(const AServiceTarget* target) const
{
	return target->IsUnitTarget() ? CalculateBasePriority(target->GetUnit(), target->GetType()) : 100;
}

int ACleanerControllerList::CalculateBasePriority(const AUnit* unit, AServiceTarget::TargetType) const
{
	const ACommonBuildingComponent& building = *static_cast<const AUnitBuilding*>(unit)->GetCommonBuildingComponent();
	const int dirt = static_cast<int>((-building.GetCleanliness() + 1.0f) * 100.0f);
	const int priority = static_cast<int>(100.0f * building.GetCleanPriority()) + dirt;
	return building.IsCleanNowRequested() ? priority + 200 : priority;
}

float ACleanerControllerList::CalculatePriorityModifier(AActualStaffController* controller, AUnit* unit) const
{
	constexpr float NEAR = 100.0f; // squared
	const TVector3 way = controller->GetOwner()->GetSteer().GetPosition() - unit->GetSteer().GetPosition();
	const float distanceSq = way.x * way.x + way.z * way.z;
	return distanceSq < NEAR ? 1.0f : NEAR / distanceSq;
}

bool ACleanerControllerList::AssignStaffTask(AUnit& staff, AServiceTarget* target)
{
	AUnit* building = target ? target->GetUnit() : nullptr;
	return building && staff.GetSteer().Command_SetTargetBuilding(*static_cast<AUnitBuilding*>(building),
	                                                              AInteriorNetworkNames::NETWORK_CLEANERS);
}

AUnit* ACleanerControllerList::CreateNewStaffAux(AActualStaffController* controller)
{
	AUnitBuilding* depot = static_cast<AUnitBuilding*>(controller->GetOwner());
	const TVector3 position = depot->GetSteer().GetPosition();
	auto* cleaner =
	    static_cast<AUnitStaff*>(AUnitManager::GetUnitManager()->CreateUnit("cleaner", position, TVector3::VEC_POSX));
	cleaner->SetDepot(depot);
	depot->UnitEnterBuildingNetwork(*cleaner, AInteriorNetworkNames::NETWORK_SPECIAL, 0);
	return cleaner;
}
