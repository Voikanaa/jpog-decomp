#include "game/AMiniGameState.h"

#include "game/AAnimatableObject.h"
#include "game/ASteer.h"
#include "game/AUnitSelection.h"
#include "game/AUnitTraits.h"
#include "game/AVisibleUnit.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/TSkeleton.h"

#include <cmath>

using Toshi::TVector3;

void AMiniGameState::GetUnitCollisionCentre(AUnit* unit, TVector3& centre)
{
	if (!unit)
		return;
	unit->GetSteerPointer()->GetPosition(centre);
	if (!unit->IsA(AVisibleUnit::m_sClass))
		return;
	AAnimatableObject* object = static_cast<AVisibleUnit*>(unit)->GetAnimatableObject();
	TVector3 offset;
	if (const Toshi::TSkeletonBone* bone = object->GetBoneByName("Center"))
	{
		const TVector3& translation = jpog::GetBaseTranslation(*bone);
		const TVector3 facing = unit->GetSteerPointer()->GetFacingDir();
		const float angle =
		    static_cast<float>(std::atan2(static_cast<double>(facing.x), static_cast<double>(facing.z)));
		// The model stands up along its z axis.
		offset = TVector3(translation.x, 0.0f, translation.y);
		offset.RotateY(angle + Toshi::TMath::PI);
	}
	else
	{
		AUnitSelection::GetExactUnitPosition(unit, offset);
	}
	centre += offset; // quirk: without the bone it is the unit's position twice
}

float AMiniGameState::GetUnitCollisionRadius(AUnit* unit)
{
	return unit ? unit->GetTrait(TRAIT_COLLISION_RADIUS) : -1.0f;
}
