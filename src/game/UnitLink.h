#pragma once

#include "common/abi.h"
#include "game/AUnitProxy.h"

namespace Toshi
{
class TResource;
class TVector2;
class TVector3;
} // namespace Toshi

class AAnimationSystem;
class AUnit;
class ASecurityCameraComponent;

namespace jpog
{

// What the portable game code needs from the running game for units. Each program defines these.

// The root task's; null before it has one.
AAnimationSystem* GetAnimationSystem();
// The part of the park's scene for objects without a shadow.
Toshi::TResource* GetSceneNode();

// The part of the park's scene for a kind of units, with or without shadows (AVisibleUnit::GetSceneGraphType).
Toshi::TResource* GetSceneNode(bool hasShadow, int kind);
// The part for members of a herd.
Toshi::TResource* GetFlockSceneNode();

// ASecurityCameraComponent::AlertBreakout: gives whether the camera saw the unit that broke out.
bool AlertCameraOfBreakout(ASecurityCameraComponent& camera, const Toshi::TVector2& position,
                           const Toshi::TManagedPtr<AUnitProxy>& unit);

// How high the water of the park is.
float GetWaterHeight();

// AMissionController::IsMissionAction; -1 is the current mission.
bool IsMissionAction(int mission);

// AParticleSystem: the splash with the settings "Large_footstep" of its library, and sparks that fly up.
void CreateFootstepSplash(const Toshi::TVector3& position, const Toshi::TVector3& direction);
void CreateSparks(const Toshi::TVector3& position);

// What AParticleSystem::StopOwnedParticles does: ends the effects that belong to a unit.
void StopOwnedParticles(AUnit& unit);

} // namespace jpog
