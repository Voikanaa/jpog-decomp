#pragma once

#include "game/AFeatureInfo.h"
#include "game/ColourCorrection.h"
#include "game/ParkState.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"

#include <array>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace Toshi
{
class TGUIInterface;
class TGUIScreen;
class TLightingNode;
class TRenderInterface;
} // namespace Toshi

class ARootState;
class AUnit;
class AUnitProxy;

// Stands in for the camera, which isn't reimplemented yet.
class ASecurityCameraComponent
{
public:
	bool m_bSees = false;
	int m_iAlerts = 0;
	AUnitProxy* m_pUnit = nullptr;
};

namespace jpog::test
{

class FakeColours : public jpog::ColourCorrection
{
public:
	bool IsCapable() override { return m_bCapable; }
	bool IsEnabled() override { return m_bEnabled; }
	void Enable(bool enable) override { m_bEnabled = enable && m_bCapable; }
	float GetBrightness() const override { return m_fBrightness; }
	void SetBrightness(float brightness) override { m_fBrightness = brightness; }
	float GetContrast() const override { return m_fContrast; }
	void SetContrast(float contrast) override { m_fContrast = contrast; }
	float GetGamma() const override { return m_fGamma; }
	void SetGamma(float gamma) override { m_fGamma = gamma; }

	bool m_bCapable = true;
	bool m_bEnabled = false;
	float m_fBrightness = 0.5f;
	float m_fContrast = 0.5f;
	float m_fGamma = 0.5f;
};

inline FakeColours g_oColours;

// The park that ASaveData writes about, and what it saves or loads as the root task.
inline ParkSummary g_oPark;
inline AVisitorTypeInfo::VisitorExperienceType g_eNextVisitor = AVisitorTypeInfo::EXPERIENCE_NEUTRAL;
inline std::function<void(ASaveData&)> g_fnRootTask;

// The game's random numbers: the same ones in every run, so that a failure can be repeated.
struct SeededRandom : Toshi::TRandom
{
	SeededRandom() { SetSeed(1); }
};
inline SeededRandom g_oRandom;

// The park's terrain; flat without it.
inline std::function<float(float x, float z)> g_fnGroundHeight;
inline Toshi::TLightingNode* g_apSceneLights[10] = {};     // by SceneLights
void CreateSceneLights(Toshi::TRenderInterface& renderer); // which destroys them, with all that is below them
inline float g_fVisibility = 1.0f;                         // from any place to another; they are obstructed below 1
inline Toshi::TVector3 g_oCameraPosition;
struct TestDecal
{
	Toshi::TVector2 min;
	Toshi::TVector2 max;
	Toshi::TVector3 colour;
	float alpha;
};
inline std::vector<TestDecal> g_aDecals; // that were ever made
inline ACameraManager* g_pCameraManager = nullptr;
inline ATarget* g_pTarget = nullptr;

// The keys that move the cursor (Keyboard.h), by set: up, down, left, right.
inline std::array<std::array<int, 4>, 2> g_aaiCursorKeys = {};
// What is written on the keys, by doodad.
inline std::map<int, std::string> g_oKeyLabels;

inline AFeatureInfo g_oFeatures;
inline bool g_bMissionRunning = false;
inline unsigned int g_uiDisabledSystems = 0; // AGameController::GAMESYSTEMS
inline bool g_bMissionPaused = false;
inline bool g_bMissionTutorial = false;
inline bool g_bMissionSafari = false;
inline const AUnit* g_pSafariGameVehicle = nullptr; // of the mini game that runs
inline std::function<ARootState*()> g_makeSafariGame;
inline int g_iMaterialLibrary = -1; // the last one loaded
inline std::set<int> g_oLoadedLibraries;
inline bool g_bParkVisible = true;
inline bool g_bCheatMode = false;
inline bool g_bMoneyIgnored = false;
inline std::vector<std::string> g_aShown; // the messages and movies
inline int g_iActiveCheat = -1;
inline int g_iMusic = -1;

// The screen of the game, whose icons are ten times as far from the corner as in the park.
inline Toshi::TGUIInterface* g_pGuiInterface = nullptr;
inline Toshi::TGUIScreen* g_pGuiScreen = nullptr;
inline bool g_bUnitIconsShown = true;

// Loading a saved game.
inline bool g_bIsLoading = false;
inline bool g_bNoParkEvents = false;
inline float g_fLoadingProgress = 0.0f;

} // namespace jpog::test
