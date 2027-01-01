#include "game/AMiniGameState.h"

#include "game/AAnimatableObject.h"
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AGUISystem.h"
#include "game/ASteer.h"
#include "game/AUnitSelection.h"
#include "game/AUnitTraits.h"
#include "game/AVisibleUnit.h"
#include "game/UnitLink.h"
#include "toshi/gui/TGUIRectangle.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/TSkeleton.h"

#include <algorithm>
#include <cmath>

using Toshi::TGUIRectangle;
using Toshi::TVector3;

namespace
{

// ARenderer::ConvertBBoxToScreenCoords: a square around a sphere.
TGUIRectangle GetScreenSquare(const TVector3& centre, float radius)
{
	constexpr float MIN_RADIUS = 4.0f;
	TVector3 side = TVector3::VEC_POSX;
	side.Multiply(std::max(radius, MIN_RADIUS));
	side.RotateY(ACameraManager::GetCameraManager()->GetActiveCamera()->GetRotation() + Toshi::TMath::PI);
	TVector3 left = centre + side;
	TVector3 right = centre - side;
	jpog::ConvertToScreenCoords(left);
	jpog::ConvertToScreenCoords(right);
	const float size = right.x - left.x;
	return {static_cast<int>(left.x), static_cast<int>(left.y - size / 2.0f), static_cast<int>(size),
	        static_cast<int>(size)};
}

} // namespace

bool AMiniGameState::GetScreenBBox(const Toshi::TManagedPtr<AUnitProxy>& unit, TGUIRectangle& rectangle)
{
	AUnit* pointer = unit ? unit->GetUnit() : nullptr;
	return pointer && GetScreenBBox(pointer, rectangle);
}

bool AMiniGameState::GetScreenBBox(AUnit* unit, TGUIRectangle& rectangle)
{
	TVector3 centre;
	GetUnitCollisionCentre(unit, centre);
	TVector3 place = centre;
	jpog::ConvertToScreenCoords(place);
	const int x = static_cast<int>(place.x);
	const int y = static_cast<int>(place.y);
	const Toshi::TGUIScreen& screen = *AGUISystem::GetGUISystem()->GetScreen();
	if (x < 0 || x >= screen.GetWidth() || y < 0 || y >= screen.GetHeight())
		return false;
	rectangle = GetScreenSquare(centre, GetUnitCollisionRadius(unit));
	return true;
}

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
