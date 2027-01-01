#pragma once

#include "common/abi.h"
#include "game/AMaterialLibraryFiles.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/containers/TManagedPtr.h"
#include "toshi/kernel/math/TRandom.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/render/TRenderInterface.h"

#include <memory>

namespace Toshi
{
class AMoviePlayer;
class TCString;
class TLString;
} // namespace Toshi

class AAnimationSystem;
class ACameraManager;
class AFeatureInfo;
class AFrontEndController;
class AGameController;
class AInputHandler;
class AMissionController;
class AOptions;
class ARenderer;
class AGUISystem;
class AParticleSystem;
class ARootStateController;
class ASaveData;
class ASoundManager;
class AUnitManager;
class AVibrationManager;

// The game's root task (SimJP.exe), a child of AApplication's Update2 task. Its constructor allocates the game's
// systems and OnCreate brings them up. It also has the controllers of the front end and of the game around a park, the
// material libraries and the graphics options. The layout is not the original's.
class ARootTask : public Toshi::TTask
{
public:
	ARootTask();
	~ARootTask() override;

	Toshi::TClass& GetClass() const override;
	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;
	void OnChildDied(const Toshi::TClass& childClass, const Toshi::TTask* child) override;
	void OnActivate() override;
	void OnDeactivate() override;

	Toshi::TManagedPtr<Toshi::TRenderInterface> GetRenderInterface();
	AOptions* GetOptions();
	AFrontEndController* GetFrontEndController() const;
	AGameController* GetGameController();
	AUnitManager* GetUnitManager(); // of the game controller
	AAnimationSystem* GetAnimationSystem();
	AGUISystem* GetGUISystem();
	AInputHandler* GetInputSystem();
	Toshi::TRandom& GetRandom();
	ARenderer* GetARenderer();
	ARootStateController* GetRootStateController() const;
	ASoundManager* GetSoundSystem();
	AMissionController* GetMissionController();
	AFeatureInfo* GetFeatureInfo();
	ACameraManager* GetCameraManager() const;
	Toshi::AMoviePlayer* GetMoviePlayer();
	AParticleSystem* GetParticleSystem() const;

	// The front end's material libraries and its task.
	void LoadFrontEndController();
	void UnloadFrontEndController();
	// The game around a park: its material libraries, the AGameController and the camera. Loading shows a bar.
	void LoadGameController();
	void UnloadGameController();
	void UnloadDinosaurLibraries(); // those of the species
	bool IsRenderWorld();           // whether there is a park to draw

	// The bar while the game loads. The text and the tip are ignored.
	void StartLoadingProgress();
	void IncrementLoadingProgress(float amount, const char* message, int tip);
	void EndLoadingProgress();
	static void TSTDCALL ShowLoadTip(bool isShown); // nothing shows it

	// A message on the HUD of the current state.
	void SetStatusMessage(const char* message);
	void SetStatusMessage(const Toshi::TCString& message);
	void SetStatusMessage(const Toshi::TLString& message);

	// The whole game.
	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);
	bool IsDeserialising();

	void SetCheatMode(bool isCheatMode);
	bool IsCheatMode() const;
	Toshi::TPCString GetSkuString(); // "win"
	const char* GetSkuName();
	void TestMemoryPoint(); // does nothing

	// Copy the graphics settings from the options to AOptionLogic and back. Quirk: the brightness
	// is read as "ScreenBrightess" and written as "ScreenBrightness", and the windowed flag is
	// only read, as in the original.
	static void TSTDCALL DeserialiseOptions();
	static void TSTDCALL SerialiseOptions();
	// Applies the graphics options: far clip and fade distances (DrawDistance), terrain level of
	// detail (TerrainDetail), water (TerrainDetail, high with WaterReflection) and sky
	// (TerrainQuality) settings, particle detail (Effects) and the weather's scattering offset.
	static void TSTDCALL ResetOptions();

	static float TSTDCALL GetFarClip();
	static void TSTDCALL SetFarClip(float farClip);
	static void TSTDCALL GetWaterSettings(int& segments, int& rings);
	static void TSTDCALL SetWaterSettings(int segments, int rings);
	static void TSTDCALL GetSkySettings(int& segments, int& slices, float& height);
	static void TSTDCALL SetSkySettings(int segments, int slices, float height);

	// The game's material libraries (AMaterialLibraryFiles), reference counted: the first reference
	// loads the library, the last one unloads it. Libraries 0-6 are the GUI's.
	void LoadMaterialLibrary(int library);
	void UnloadMaterialLibrary(int library);
	bool IsLoadedMaterialLibrary(int library);
	int FindMaterialLibrary(const char* name);
	const char* GetMaterialLibraryName(int library);

	static Toshi::TClass m_sClass;

protected:
	void OnDestroy() override;

private:
	void AllocateRenderInterface();
	void AllocateARenderer();
	void AllocateCameraManager();
	void AllocateGUISystem();
	void AllocateAnimationSystem();
	void AllocateInputSystem();
	void AllocateGameStateController();
	void AllocateMissionController();
	void AllocateSoundSystem();
	// Opens the display in the options' mode (640x480x32 fullscreen by default), falling back to
	// 16-bit colour.
	bool CreateRenderInterface();
	// The best device for the mode, trying the depth/stencil formats in the game's order.
	const Toshi::TRenderAdapter::Mode::Device* CreateDisplayDevice(Toshi::TRenderInterface::DisplayParams& params,
	                                                               bool bestDepth);
	void InitialiseConstants();
	void ActivateSystems(bool isActive); // our name
	void FinishFrontEndLoading();        // shows the park
	// Passes the water, sky and fade settings to the park's terrain, if there is one, and turns light
	// scattering off when the terrain shader is not the high-end one.
	void InitTerrain();
	void CreateARenderer();
	void CreateAnimationSystem();
	// Creates the input handler and the vibration manager, which then starts inactive.
	void CreateInputSystem();
	// Drops the GUI system if it cannot be created.
	void CreateGUISystem();
	void CreateGameStateController();
	void CreateMissionController();
	void CreateSoundSystem();
	void CreateCameraManager();

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	struct MaterialLibrary
	{
		unsigned int uiHandle = 0xFFFFFFFFu; // TMaterialLibraryManager handle
		int iRefCount = 0;
	};

	static float sm_fFarClip;
	static int sm_iSkySegs;
	static int sm_iSkySlices;
	static float sm_fSkyHeight;
	static int sm_iWaterSegs;
	static int sm_iWaterRings;
	static bool sm_bShowLoadTip;

	AOptions* m_pOptions = nullptr;                                 // original +0x24
	Toshi::TManagedPtr<Toshi::TRenderInterface> m_pRenderInterface; // original +0xD0
	ARenderer* m_pARenderer = nullptr;                              // original +0xD4
	AFrontEndController* m_pFrontEndController = nullptr;           // original +0x28
	AGameController* m_pGameController = nullptr;                   // original +0x2C
	Toshi::TRandom m_oRandom;                                       // original +0x3C
	AAnimationSystem* m_pAnimationSystem = nullptr;                 // original +0x30
	AGUISystem* m_pGUISystem = nullptr;                             // original +0x34
	AInputHandler* m_pInputHandler = nullptr;                       // original +0x38
	ARootStateController* m_pRootStateController = nullptr;         // original +0xD8
	ASoundManager* m_pSoundManager = nullptr;                       // original +0xDC
	AMissionController* m_pMissionController = nullptr;             // original +0xE0
	AFeatureInfo* m_pFeatureInfo = nullptr;                         // original +0xE4
	AVibrationManager* m_pVibrationManager = nullptr;               // original +0xE8
	ACameraManager* m_pCameraManager = nullptr;                     // original +0xEC
	std::unique_ptr<Toshi::AMoviePlayer> m_pMoviePlayer;            // original +0xF0
	AParticleSystem* m_pParticleSystem = nullptr;                   // original +0xF4

	MaterialLibrary m_aMaterialLibraries[AMaterialLibraryFiles::COUNT]; // original +0xF8
	bool m_bIsCheatMode = false;                                        // original +0x1C8
	bool m_bIsDeserialising = false;                                    // original +0x1C9
	float m_fLoadingProgress = 0.0f;                                    // original +0x1CC
	float m_fMaxLoadingProgress = 0.0f;                                 // original +0x1D0
};
