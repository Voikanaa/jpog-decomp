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
class TQuaternion;
class TResource;
class TVector2;
class TVector3;
} // namespace Toshi

class AAnimationSystem;
class ACamera;
class AElectricFenceParticles;
class AFireParticles;
class ALensFlareLocatorParticles;
class ALensFlareParticles;
class AParticles;
class ARootState;
class ASmokeParticles;
class ASplashParticles;
class AUnit;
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
bool ConvertToScreenCoords(const ACamera& camera, const Toshi::TVector3& position, Toshi::TVector2& screen);
// ARenderer::ConvertScreenCoordsToWorldCoords: the line of sight through a pixel.
void ConvertScreenCoordsToWorldCoords(const Toshi::TVector3& cameraPosition, const Toshi::TQuaternion& orientation,
                                      const Toshi::TVector2& screen, Toshi::TVector3& origin,
                                      Toshi::TVector3& direction);
// AMinimap::Refresh of the park's map.
void RefreshMinimap(unsigned int left, unsigned int top, unsigned int right, unsigned int bottom);
float GetFarClip(); // how far the camera sees (of the ARenderer)
// AFloatHudElement::AddTimedFloat: a text that rises from a place in the park for some seconds.
void ShowFloatingText(const Toshi::TLString& text, const Toshi::TGUIColour& colour, const Toshi::TVector3& position,
                      float duration, float height);
void ShowFloatingName(const Toshi::TLString& text, const Toshi::TGUIColour& colour,
                      const Toshi::TVector3& position); // AFloatHudElement::AddFloat: for one frame

// AParticleSystem::CreateLensFlareParticles, null if there are too many.
ALensFlareParticles* CreateLensFlares();
ALensFlareLocatorParticles* CreateLocatorLensFlares(); // CreateLensFlareLocatorParticles

// AParticleSystem::CreateElectricFenceParticles: sparks at a section of a fence of one of three sizes; null if there
// are too many. StopParticles deletes them.
AElectricFenceParticles* CreateElectricFence(const Toshi::TVector3& position, int size, bool isAlongZ);
void StopElectricFence(AElectricFenceParticles* particles);

// AParticleSystem::CreateSplashParticles with a setting of its library, CreateFireParticles, CreateSmokeParticles (null
// if there are too many) and StopParticles. FindParticleSetting is AAnimParticleLibrary::GetSetting.
AAnimParticleLibrary::AAnimParticleSetting* FindParticleSetting(const Toshi::TCString& name);
ASplashParticles* CreateSplash(const Toshi::TVector3& position, const Toshi::TVector3& direction,
                               const AAnimParticleLibrary::AAnimParticleSetting& setting, float amount);
AFireParticles* CreateFire(const Toshi::TVector3& position);
ASmokeParticles* CreateSmoke(const Toshi::TVector3& position);
void StopParticles(AParticles* particles);

// What AParticleSystem::StopOwnedParticles does: ends the effects that belong to a unit.
void StopOwnedParticles(AUnit& unit);

} // namespace jpog
