#include "game/ADinoVetControllerList.h"

#include "game/AActualStaffController.h"
#include "game/AUnitHelicopter.h"
#include "game/AUnitManager.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector3;

namespace
{

constexpr int MAX_CONTROLLERS = 40;
constexpr int PRIORITY = 100; // of everything

} // namespace

JPOG_DEFINE_CLASS(ADinoVetControllerList, AActualStaffControllerList)

ADinoVetControllerList::ADinoVetControllerList() : AActualStaffControllerList(MAX_CONTROLLERS, false)
{
}

ADinoVetControllerList::~ADinoVetControllerList() = default;

bool ADinoVetControllerList::Serialise(ASaveData& data)
{
	AActualStaffControllerList::Serialise(data);
	return true;
}

bool ADinoVetControllerList::Deserialise(ASaveData& data)
{
	AActualStaffControllerList::Deserialise(data);
	return true;
}

int ADinoVetControllerList::CalculateBasePriority(const AServiceTarget* target) const
{
	return target->IsUnitTarget() ? CalculateBasePriority(target->GetUnit(), target->GetType()) : PRIORITY;
}

int ADinoVetControllerList::CalculateBasePriority(const AUnit*, AServiceTarget::TargetType) const
{
	return PRIORITY;
}

float ADinoVetControllerList::CalculatePriorityModifier(AActualStaffController*, AUnit*) const
{
	return 1.0f;
}

bool ADinoVetControllerList::AssignStaffTask(AUnit& staff, AServiceTarget* target)
{
	return static_cast<AUnitHelicopter&>(staff).AssignTask(target);
}

AUnit* ADinoVetControllerList::CreateNewStaffAux(AActualStaffController* controller)
{
	auto* helicopter = static_cast<AUnitHelicopter*>(
	    AUnitManager::GetUnitManager()->CreateUnit("vetcopt", TVector3::VEC_ZERO, TVector3::VEC_POSX));
	helicopter->SetDepot(controller->GetOwner());
	helicopter->AssignTask(nullptr);
	return helicopter;
}
