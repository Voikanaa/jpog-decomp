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
class AAnimBreakpoint;
class JPOG_MULTIPLE_INHERITANCE AVisibleUnit;
struct AAnimFnPtrWrapper;

namespace jpog
{

// What the portable game code needs from the running game for units. Each program defines these.

// The root task's; null before it has one.
AAnimationSystem* GetAnimationSystem();
// The part of the park's scene for objects without a shadow.
Toshi::TResource* GetSceneNode();

// ASecurityCameraComponent::AlertBreakout: gives whether the camera saw the unit that broke out.
bool AlertCameraOfBreakout(ASecurityCameraComponent& camera, const Toshi::TVector2& position,
                           const Toshi::TManagedPtr<AUnitProxy>& unit);

// Calls the member function of a unit.
void CallUnit(AVisibleUnit& unit, const AAnimFnPtrWrapper& method, const AAnimBreakpoint& breakpoint);

// What AParticleSystem::StopOwnedParticles does: ends the effects that belong to a unit.
void StopOwnedParticles(AUnit& unit);

} // namespace jpog
