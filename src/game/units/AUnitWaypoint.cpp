#include "game/units/AUnitWaypoint.h"

#include "game/AAnimatableObject.h"
#include "game/AParkManager.h"
#include "game/ASteer.h"
#include "game/AWeatherManager.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AUnitWaypoint, AUnitStaff)

AUnitWaypoint::AUnitWaypoint() = default;
AUnitWaypoint::~AUnitWaypoint() = default;

bool AUnitWaypoint::IsSerialiseable()
{
	return false;
}

bool AUnitWaypoint::OnCreate()
{
	AVisibleUnit::OnCreate();
	GetAnimatableObject()->PlayAnim(OBJECT_ANIM_BLD, "wpoint_lp", true, false);
	GetAnimatableObject()->SetUpdateModel(false);
	return true;
}

void AUnitWaypoint::Imp_UpdateControl(float time)
{
	AVisibleUnit::Imp_UpdateControl(time);
}

void AUnitWaypoint::Imp_UpdateAesthetics(float time)
{
	GetAnimatableObject()->SetQuatDirect(AParkManager::GetWeatherManager()->GetWindObjectFacing());
	GetAnimatableObject()->SetTranslateDirect(m_pSteer->GetPosition());
	AVisibleUnit::Imp_UpdateAesthetics(time);
}
