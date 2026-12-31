#pragma once

#include "common/abi.h"
#include "game/AAnimParticleLibrary.h"
#include "game/AUnitProxy.h"

namespace Toshi
{
class TGUIColour;
class TGUIScreen;
class TGUITextureSection;
class TLString;
class TPCString;
class TResource;
class TVector2;
class TVector3;
} // namespace Toshi

class AAnimationSystem;
class AElectricFenceParticles;
class ALensFlareLocatorParticles;
class ALensFlareParticles;
class ARootState;
class ARopeParticles;
class ASplashParticles;
class AUnit;
class ASecurityCameraComponent;
class PGUIMenuTreeItemStyle;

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
// The part for what the visitors carry.
Toshi::TResource* GetAttachmentSceneNode();
// Of the active camera.
Toshi::TVector3 GetCameraPosition();

// ASecurityCameraComponent::AlertBreakout: gives whether the camera saw the unit that broke out.
bool AlertCameraOfBreakout(ASecurityCameraComponent& camera, const Toshi::TVector2& position,
                           const Toshi::TManagedPtr<AUnitProxy>& unit);

// How high the water of the park is.
float GetWaterHeight();

// Of the AMissionController: a mission about shooting, one about a safari, and one that teaches the game; -1 is the
// current one.
bool IsMissionAction(int mission);
bool IsMissionSafari(int mission);
bool IsMissionTutorial(int mission);

// AMiniGameController::CreateMiniGame for a safari in the car of the player. The state is for TransferControl.
ARootState* CreateSafariGame(AUnit& vehicle);
bool IsInSafariGame(const ARootState& state, const AUnit& vehicle); // an AMiniSafariState with this car

// AParticleSystem: the splash with the settings "Large_footstep" of its library, and sparks that fly up.
void CreateFootstepSplash(const Toshi::TVector3& position, const Toshi::TVector3& direction);
void CreateSparks(const Toshi::TVector3& position);

// The game's screen, and a picture of its GUI (AGUISystem).
Toshi::TGUIScreen* GetGUIScreen();
Toshi::TGUITextureSection* FindTextureSection(const Toshi::TPCString& name);
PGUIMenuTreeItemStyle* GetOrderMenuStyle(); // of the menus with units' orders
// Whether the current state shows the icons over the units (a flag of its AGUIGameHUD).
bool AreUnitIconsShown();
// ARenderer::ConvertToScreenCoords: from a place in the park to pixels.
void ConvertToScreenCoords(Toshi::TVector3& position);
// AFloatHudElement::AddTimedFloat: a text that rises from a place in the park for some seconds.
void ShowFloatingText(const Toshi::TLString& text, const Toshi::TGUIColour& colour, const Toshi::TVector3& position,
                      float duration, float height);
void ShowFloatingName(const Toshi::TLString& text, const Toshi::TGUIColour& colour,
                      const Toshi::TVector3& position); // AFloatHudElement::AddFloat: for one frame

// AParticleSystem::CreateLensFlareParticles, null if there are too many, and StopParticles, which deletes them.
ALensFlareParticles* CreateLensFlares();
ALensFlareLocatorParticles* CreateLocatorLensFlares(); // CreateLensFlareLocatorParticles
void StopLensFlares(ALensFlareParticles* flares);

// AParticleSystem::CreateElectricFenceParticles: sparks at a section of a fence of one of three sizes; null if there
// are too many. StopParticles deletes them.
AElectricFenceParticles* CreateElectricFence(const Toshi::TVector3& position, int size, bool isAlongZ);
void StopElectricFence(AElectricFenceParticles* particles);

// AParticleSystem::CreateRopeParticles, null if there are too many, and StopParticles.
ARopeParticles* CreateRope();
void StopRope(ARopeParticles* rope);

// AParticleSystem::CreateSplashParticles with a setting of its library, CreateFireParticles, CreateSmokeParticles (null
// if there are too many) and StopParticles. FindParticleSetting is AAnimParticleLibrary::GetSetting.
AAnimParticleLibrary::AAnimParticleSetting* FindParticleSetting(const Toshi::TCString& name);
ASplashParticles* CreateSplash(const Toshi::TVector3& position, const Toshi::TVector3& direction,
                               const AAnimParticleLibrary::AAnimParticleSetting& setting, float amount);
ASplashParticles* CreateFire(const Toshi::TVector3& position);
ASplashParticles* CreateSmoke(const Toshi::TVector3& position);
void StopParticles(ASplashParticles* particles);

// What AParticleSystem::StopOwnedParticles does: ends the effects that belong to a unit.
void StopOwnedParticles(AUnit& unit);

} // namespace jpog
