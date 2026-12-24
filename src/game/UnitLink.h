#pragma once

#include "common/abi.h"
#include "game/AUnitProxy.h"

namespace Toshi
{
class TResource;
class TVector2;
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

// What AParticleSystem::StopOwnedParticles does: ends the effects that belong to a unit.
void StopOwnedParticles(AUnit& unit);

} // namespace jpog
