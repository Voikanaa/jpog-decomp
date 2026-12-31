#include "game/TestParkState.h"

#include "game/AMaterialLibraryFiles.h"
#include "game/AParkManager.h"
#include "game/AParticleSystem.h"
#include "game/ARootStateController.h"
#include "game/AUnitProxy.h"
#include "game/Ground.h"
#include "game/Keyboard.h"
#include "game/UnitLink.h"
#include "simjpterrain/APerlinNoise.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/TRenderInterface.h"
#include "toshi/render/TSceneObject.h"

#include <cstdlib>

jpog::ParkSummary jpog::GetParkSummary()
{
	return test::g_oPark;
}

AVisitorTypeInfo::VisitorExperienceType jpog::GetRandomVisitorExperienceType()
{
	return test::g_eNextVisitor;
}

void jpog::SerialiseRootTask(ASaveData& data)
{
	test::g_fnRootTask(data);
}

void jpog::DeserialiseRootTask(ASaveData& data)
{
	test::g_fnRootTask(data);
}

Toshi::TLString jpog::GetLocalisedKeyName(int doodad)
{
	const auto label = test::g_oKeyLabels.find(doodad);
	if (label == test::g_oKeyLabels.end())
		return Toshi::TLString();
	return Toshi::TSystem::GetLocale()->GetTemporary(Toshi::TWString(label->second.c_str()));
}

void jpog::SetCursorKeys(int set, int up, int down, int left, int right)
{
	test::g_aaiCursorKeys[static_cast<std::size_t>(set)] = {up, down, left, right};
}

// A test's key for "Jump" is called "KEY Jump".
Toshi::TLString jpog::GetCommandKeyName(const Toshi::TPCString& command)
{
	Toshi::TWString name("KEY ");
	name += Toshi::TWString(*command);
	return Toshi::TSystem::GetLocale()->GetTemporary(name);
}

Toshi::TRandom& jpog::GetGameRandom()
{
	return test::g_oRandom;
}

float jpog::GetGroundHeight(float x, float z)
{
	return test::g_fnGroundHeight ? test::g_fnGroundHeight(x, z) : 0.0f;
}

void jpog::PutOnGround(Toshi::TVector3& position)
{
	position.y = -GetGroundHeight(position.x, position.z);
}

// The ground is flat for this.
float jpog::GetDistanceToGround(const Toshi::TVector3& origin, const Toshi::TVector3& direction, float maxDistance)
{
	const float distance = (-GetGroundHeight(origin.x, origin.z) - origin.y) / direction.y;
	return direction.y > 0.0f && distance >= 0.0f && distance <= maxDistance ? distance : -1.0f;
}

// A real one needs the terrain's virtual functions.
Toshi::TTerrainDecal* jpog::CreateDecal(Toshi::TVector2 (&corners)[4], Toshi::TVector2 (&)[4], Toshi::TMaterial*,
                                        const Toshi::TVector3& colour, int, float alpha)
{
	test::g_aDecals.push_back({corners[0], corners[2], colour, alpha});
	return nullptr;
}

void jpog::DestroyDecal(Toshi::TTerrainDecal* decal)
{
	if (decal)
		AParkManager::GetTerrain()->DestroyDecal(decal);
}

Toshi::TMaterial* jpog::GetGameMaterial(unsigned int)
{
	return nullptr;
}

Toshi::TTextureResource* jpog::GetGameTexture(unsigned int)
{
	return nullptr;
}

Toshi::TMaterial* jpog::GetRoadMaterial(RoadMaterial)
{
	return nullptr;
}

Toshi::TMaterial* jpog::GetSafariPointMaterial()
{
	return nullptr;
}

void jpog::test::CreateSceneLights(Toshi::TRenderInterface& renderer)
{
	for (auto*& light : g_apSceneLights)
		light = static_cast<Toshi::TLightingNode*>(
		    renderer.CreateResource(&Toshi::TLightingNode::m_sClass, "lights", nullptr));
}

Toshi::TLightingNode* jpog::GetSceneLights(SceneLights lights)
{
	return test::g_apSceneLights[lights];
}

APerlinNoise& jpog::GetNoiseTexture()
{
	static APerlinNoise noise = []
	{
		APerlinNoise result;
		result.InitializeTexture(1, 4, 2.0f, 0.5f, 0.0f, 0.0f, 0.0f, 0.0f, 16.0f, 16.0f);
		return result;
	}();
	return noise;
}

bool jpog::IsLineObstructed(const Toshi::TVector3&, const Toshi::TVector3&, float* visibility)
{
	if (visibility)
		*visibility = test::g_fVisibility;
	return test::g_fVisibility < 1.0f;
}

AFeatureInfo& jpog::GetFeatureInfo()
{
	return test::g_oFeatures;
}

jpog::ColourCorrection& jpog::GetColourCorrection()
{
	return test::g_oColours;
}

bool jpog::AlertCameraOfBreakout(ASecurityCameraComponent& camera, const Toshi::TVector2&,
                                 const Toshi::TManagedPtr<AUnitProxy>& unit)
{
	++camera.m_iAlerts;
	camera.m_pUnit = unit.Get();
	return camera.m_bSees;
}

bool jpog::AreParkEventsDisabled()
{
	return test::g_bNoParkEvents;
}

bool jpog::IsLoadingGame()
{
	return test::g_bIsLoading;
}

void jpog::IncrementLoadingProgress(float amount)
{
	test::g_fLoadingProgress += amount;
}

Toshi::TVector2 jpog::GetGUIScreenSize()
{
	return Toshi::TVector2(800.0f, 600.0f);
}

Toshi::TVector2 jpog::GetRenderScreenSize()
{
	return Toshi::TVector2(1600.0f, 1200.0f);
}

void jpog::StopSound(int)
{
}

int jpog::FindMaterialLibrary(const char* name)
{
	return AMaterialLibraryFiles::Find(name);
}

const char* jpog::GetMaterialLibraryName(int library)
{
	return AMaterialLibraryFiles::GetName(library);
}

void jpog::LoadMaterialLibrary(int library)
{
	test::g_iMaterialLibrary = library;
	test::g_oLoadedLibraries.insert(library);
}

void jpog::UnloadMaterialLibrary(int library)
{
	test::g_iMaterialLibrary = -1;
	test::g_oLoadedLibraries.erase(library);
}

bool jpog::IsLoadedMaterialLibrary(int library)
{
	return test::g_oLoadedLibraries.contains(library);
}

void jpog::SetParkVisible(bool isVisible)
{
	test::g_bParkVisible = isVisible;
}

bool jpog::IsNewPark()
{
	return true;
}

void jpog::ActivateCheat(int cheat)
{
	test::g_iActiveCheat = cheat;
}

void jpog::ResetForNewGame()
{
}

void jpog::SetNewPark(bool)
{
}

void jpog::DisableGameSystems(unsigned int systems)
{
	test::g_uiDisabledSystems |= systems;
}

void jpog::EnableGameSystems(unsigned int systems)
{
	test::g_uiDisabledSystems &= ~systems;
}

bool jpog::IsMissionRunning()
{
	return test::g_bMissionRunning;
}

bool jpog::IsMissionPaused()
{
	return test::g_bMissionPaused;
}

bool jpog::IsCheatMode()
{
	return test::g_bCheatMode;
}

void jpog::QueueGameEvent(GameEvent event)
{
	test::g_aShown.push_back("event " + std::to_string(event));
}

void jpog::QueueMovie(GameMovie movie, float)
{
	test::g_aShown.push_back("movie " + std::to_string(movie));
}

void jpog::ShowHintMessage(const Toshi::TLString&)
{
	test::g_aShown.push_back("hint");
}

bool jpog::IsMoneyIgnored()
{
	return test::g_bMoneyIgnored;
}

bool jpog::IsCheatActive(int cheat)
{
	return cheat == test::g_iActiveCheat;
}

void jpog::PlayMusic(int music, float)
{
	test::g_iMusic = music;
}

bool jpog::IsMusicPlaying()
{
	return test::g_iMusic != -1;
}

AParticleSystem* jpog::GetParticleSystem()
{
	return AParticleSystem::GetInstance();
}

ATarget* jpog::GetTarget()
{
	return test::g_pTarget;
}

ACameraManager* jpog::GetCameraManager()
{
	return test::g_pCameraManager;
}

ARootStateController& jpog::GetRootStateController()
{
	// Few tests have the game's states.
	if (ARootStateController::GetRootStateController() == nullptr)
		std::abort();
	return *ARootStateController::GetRootStateController();
}
