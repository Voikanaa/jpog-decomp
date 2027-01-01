#pragma once

#include "game/AVisitorTypeInfo.h"
#include "toshi/kernel/strings/TCStringPool.h"

namespace Toshi
{
class TLString;
class TRandom;
class TVector2;
} // namespace Toshi

class ACameraManager;
class AFeatureInfo;
class ARootStateController;
class ASaveData;
class AParticleSystem;
class ATarget;

// What the portable game code needs from the running game. The original asks its globals; here each program
// that uses the code (jpog.exe, the tests) defines these functions.
namespace jpog
{

struct ParkSummary
{
	Toshi::TPCString missionName; // null without a mission
	int money = 0;
	int year = 0;
	int month = 0;
	float rating = 0.0f;
};

ParkSummary GetParkSummary();
// What the next visitor comes to see, depending on what the park is known for (AParkInfo).
AVisitorTypeInfo::VisitorExperienceType GetRandomVisitorExperienceType();

// What ARootTask::Serialise and Deserialise do: everything in the game.
void SerialiseRootTask(ASaveData& data);
void DeserialiseRootTask(ASaveData& data);

// The name of the key for a command, such as "GameSpeedUp" (AGUICommands and AInputMap).
Toshi::TLString GetCommandKeyName(const Toshi::TPCString& command);

// The random numbers of the root task.
Toshi::TRandom& GetGameRandom();

// What the mission allows, by the names of the orders and buildings.
AFeatureInfo& GetFeatureInfo();

ARootStateController& GetRootStateController();
ACameraManager* GetCameraManager();   // of the root task
AParticleSystem* GetParticleSystem(); // of the AGameController
ATarget* GetTarget();                 // what the mouse points at; of the AGameController

// Whether the player gets no messages now (AGameController::DisableGameSystems with 0x80).
bool AreParkEventsDisabled();

// Loading a saved game (ARootTask::IsDeserialising and IncrementLoadingProgress).
bool IsLoadingGame();
void IncrementLoadingProgress(float amount);

// The root task's material libraries, by index; AMaterialLibraryFiles::COUNT if there is none.
int FindMaterialLibrary(const char* name);
const char* GetMaterialLibraryName(int library);
void LoadMaterialLibrary(int library);
void UnloadMaterialLibrary(int library);
bool IsLoadedMaterialLibrary(int library);

// Whether the park is drawn, if there is one (AGameController::SetParkVisible).
void SetParkVisible(bool isVisible);

bool IsNewPark(); // rather than a saved one (AGameController::sm_bInitializePark)

// Shows a message of the head office (AHeadOfficeGameEventDialog::FadeInEvent with an EventType).
void FadeInHeadOfficeEvent(int type);

// The boxes of the head office's messages (AGameController::QueueGameEventPopup), and the movies between the game
// (QueueMovie). Our names.
enum GameEvent
{
	GAME_EVENT_FATALITY = 0,
	GAME_EVENT_PARK_OPENED = 1, // for the first time
	GAME_EVENT_MONEY_WARNING = 2
};
enum GameMovie
{
	GAME_MOVIE_BIRTHDAY = 2, // of the park
	GAME_MOVIE_STORM = 9     // a tornado comes
};
void QueueGameEvent(GameEvent event);
void QueueMovie(GameMovie movie, float delay, float maxDelay = 0.0f); // 0: no matter how late it starts
void ShowHintMessage(const Toshi::TLString& text); // AGUIGameHUD::SetHintMessage of the ADefaultState

// The sizes of the GUI's screen (AGUISystem) and of the picture in pixels (ARenderer).
Toshi::TVector2 GetGUIScreenSize();
Toshi::TVector2 GetRenderScreenSize();

void StopSound(int channel); // of the root task's ASoundManager

// The root task's AMusicManager. The numbers of the music are in ADinoList.cpp.
void PlayMusic(int music, float fadeLength);
bool IsMusicPlaying();

bool IsMissionRunning(); // of the AMissionController
bool IsMissionPaused();  // while it shows a message
bool IsCheatMode();      // of the ARootTask
bool IsMoneyIgnored();   // everything is free (AGameController::DisableGameSystems with 2)
// Whether the player turned a cheat on (ACheatActivator), and turning one on.
bool IsCheatActive(int cheat);
void ActivateCheat(int cheat);
// Of the AGameController: gets everything ready for another game, and says whether the next park is a new one.
void ResetForNewGame();
void SetNewPark(bool isNew);
// Switches parts of the game off or on (AGameController::GAMESYSTEMS).
void DisableGameSystems(unsigned int systems);
void EnableGameSystems(unsigned int systems);

} // namespace jpog
