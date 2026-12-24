#pragma once

#include "common/abi.h"
#include "game/AUnitProxy.h"

#include <functional>

namespace Toshi
{
class TClass;
class TGFXFileInstanceObject;
class TSkeleton;
class TSkeletonInstance;
class TVector2;
} // namespace Toshi

class AAnimatableObject;
class ASteerTraits;
class AUnit;
class AUnitFactoryUnitType;
class ASecurityCameraComponent;
class AAnimBreakpoint;
class JPOG_MULTIPLE_INHERITANCE AVisibleUnit;
struct AAnimFnPtrWrapper;

namespace jpog
{

// What the portable game code needs of AUnit, until that class is reimplemented. Each program defines these.
const Toshi::TManagedPtr<AUnitProxy>& GetUnitProxy(const AUnit& unit);
unsigned int GetUnitId(const AUnit& unit);
const ASteerTraits& GetUnitSteerTraits(AUnit& unit);
const Toshi::TClass& GetUnitClass(const AUnit& unit);
AUnitFactoryUnitType* GetUnitType(const AUnit& unit);
void SetUnitType(AUnit& unit, AUnitFactoryUnitType* type);
bool IsUnitDying(const AUnit& unit);
// The number of the unit among those of its type, which some have.
bool DoesHaveUnitCountIdentifier(AUnit& unit);
void SetUnitCountIdentifier(AUnit& unit, unsigned int identifier);

AUnit* CreateUnit(const Toshi::TClass& unitClass);
// Those of AUnitManager, without the ones about to go.
void ForEachUnit(const std::function<void(AUnit&)>& function);

// The same for AAnimatableObject: the skeleton of its model, and its current pose.
struct AnimatedSkeleton
{
	Toshi::TSkeleton* skeleton;
	Toshi::TSkeletonInstance* instance;
};
AnimatedSkeleton GetAnimatedSkeleton(AAnimatableObject& object);
Toshi::TGFXFileInstanceObject* GetModelInstance(AAnimatableObject& object);

// ASecurityCameraComponent::AlertBreakout: gives whether the camera saw the unit that broke out.
bool AlertCameraOfBreakout(ASecurityCameraComponent& camera, const Toshi::TVector2& position,
                           const Toshi::TManagedPtr<AUnitProxy>& unit);

// Calls the member function of a unit.
void CallUnit(AVisibleUnit& unit, const AAnimFnPtrWrapper& method, const AAnimBreakpoint& breakpoint);

} // namespace jpog
