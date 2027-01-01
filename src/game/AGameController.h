#pragma once

#include "game/AGUICommands.h"
#include "game/DeclareClass.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/strings/TCString.h"

class ACheatActivator;
class AParkManager;
class AParticleSystem;
class ARootState;
class ASaveData;
class ATarget;
class AUnitManager;

namespace Toshi
{
class TJPShadowFudgeNode;
class TLightingNode;
class TMaterial;
class TSysMaterial;
class TTextureResource;
} // namespace Toshi

// Runs the game around a park (SimJP.exe): it owns the park, its units and what the mouse points at, and has the
// lights, the pictures on the ground and the cheats. The root task has one while there is an AGameState.
class AGameController : public Toshi::TTask
{
	JPOG_DECLARE_GAME_CLASS()

public:
	enum SCENEGRAPHMODELGROUPS : int // see jpog::SceneLights
	{
		SCENEGRAPHMODELGROUP_COUNT = 11 // our name
	};
	enum MOVIE : int // by sm_saMovieNames
	{
		MOVIE_COUNT = 10, // our names
		MOVIE_NONE = 11
	};
	enum GAME_EVENT_POPUP : int // see jpog::GameEvent; our names
	{
		POPUP_FATALITY,
		POPUP_PARK_OPENED,
		POPUP_MONEY_WARNING
	};
	enum GAMESYSTEMS : int // that missions can switch off; our names
	{
		GAMESYSTEM_NONE = 0,
		GAMESYSTEM_DNA = 1,
		GAMESYSTEM_ECONOMY = 2,
		GAMESYSTEM_VISITORS = 4,
		GAMESYSTEM_CORPORATE = 8,
		GAMESYSTEM_BUILD_MENU = 0x10,
		GAMESYSTEM_ENCLOSURE_ANALYSER = 0x20,
		GAMESYSTEM_DNA_2 = 0x40,
		GAMESYSTEM_MAIL = 0x80
	};
	class MovieFinishedEvent
	{
	public:
		MOVIE m_eMovie; // our name
	};
	class FlushDinosaurModelsEvent
	{
	};

	AGameController();
	AGameController(const AGameController&) = delete;
	AGameController& operator=(const AGameController&) = delete;
	~AGameController() override;

	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;
	void OnDestroy() override;
	void OnActivate() override;
	void OnDeactivate() override;

	bool Serialise(ASaveData& data);
	bool Deserialise(ASaveData& data);

	static bool TSTDCALL IsInitialisePark(); // whether the next park is a new one rather than a saved one
	static void TSTDCALL SetInitialisePark(bool isNew);
	void ResetForNewGame();

	// Switches parts of the game off or on, by GAMESYSTEMS.
	bool AreGameSystemsDisabled(unsigned int systems) const; // any of them
	void DisableGameSystems(unsigned int systems);
	void EnableGameSystems(unsigned int systems);

	bool IsParkVisible() const;
	void SetParkVisible(bool isVisible);
	float GetWaterHeight();
	void SetWaterHeight(float height);                            // 0, whatever `height` is
	void SetAlphaUnitAmbient(float red, float green, float blue); // the light of the herds' leaders
	void UpdateMipTweaks();                                       // does nothing

	// Whether the player aims with the camera instead of the mouse.
	void UseCameraManagerAsTarget(bool isUsed);

	// A message of the head office, for the next update. With `isImmediate` it doesn't wait until the player is back in
	// the park.
	void QueueGameEventPopup(GAME_EVENT_POPUP event, bool isImmediate);

	// The movies of the events are gone: these two do nothing.
	void QueueMovie(MOVIE movie, float delay, bool canExpire, float maxDelay);
	bool PlayMovie(MOVIE movie, ARootState* next);
	static bool TSTDCALL PlayMovieInGame(const char* name);
	static bool TSTDCALL PlayMovieExplicit(const char* name, ARootState* next); // `next` follows it
	void MovieFinished(MOVIE movie);

	AUnitManager* GetUnitManager();
	AParkManager* GetParkManager();
	const AParkManager* GetParkManagerConst() const;
	ATarget* GetTarget();
	AParticleSystem* GetParticleSystem() const; // the root task's
	ACheatActivator* GetCheatActivator();

	// The groups are jpog::SceneLights.
	Toshi::TLightingNode* GetSceneGraphGroup(unsigned int group);
	Toshi::TJPShadowFudgeNode* GetShadowingSceneGraphGroup(unsigned int group); // for what has a shadow
	Toshi::TMaterial* GetMaterial(unsigned int material);                       // of the texture with the same number
	Toshi::TMaterial* GetInvalidRoadMat();
	Toshi::TTextureResource* GetTexture(unsigned int texture);

	Toshi::TEmitter<AGameController, MovieFinishedEvent>& GetMovieFinishedEmitter();
	Toshi::TEmitter<AGameController, FlushDinosaurModelsEvent>& GetFlushDinosaurModelsEmitter();

private:
	static constexpr int TEXTURE_COUNT = 17; // our name

	static bool TSTDCALL PlayMovieAux(MOVIE movie, const char* name, ARootState* next, bool isInGame);
	void LoadTextures();
	void UnloadTextures();

	static bool sm_bInitializePark;
	static const Toshi::TCString sm_saMovieNames[];

	AUnitManager* m_pUnitManager;
	AParkManager* m_pParkManager;
	ATarget* m_pTarget;
	Toshi::TLightingNode* m_apLights[SCENEGRAPHMODELGROUP_COUNT] = {};
	Toshi::TJPShadowFudgeNode* m_apShadowNodes[SCENEGRAPHMODELGROUP_COUNT] = {};
	Toshi::TSysMaterial* m_apMaterials[TEXTURE_COUNT] = {};
	Toshi::TSysMaterial* m_pInvalidRoadMaterial = nullptr;
	float m_fWaterHeight = 0.0f;
	unsigned int m_uiDisabledSystems = 0;
	bool m_bParkVisible = false;
	Toshi::TTask* m_pPointerController;
	Toshi::TEmitter<AGameController, MovieFinishedEvent> m_oMovieFinishedEmitter{this};
	Toshi::TEmitter<AGameController, FlushDinosaurModelsEvent> m_oFlushDinosaurModelsEmitter{this};
	ACheatActivator* m_pCheatActivator;
};

namespace jpog
{

// AGameController::ResetForNewGame, which the original also calls without a game controller (null).
void ResetForNewGame(AGameController* controller);

} // namespace jpog
