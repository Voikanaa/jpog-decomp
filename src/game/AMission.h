#pragma once

#include "game/ADissolveState.h"
#include "game/AGUIMenuItem.h"
#include "game/AGameDialog.h"
#include "game/AMessagePopupState.h"
#include "game/AMiniGameController.h"
#include "game/AMissionFSM.h"
#include "game/APhotoAlbum.h"
#include "game/ASteer.h"
#include "game/ATimeLeftHudElement.h"
#include "game/AUnitProxy.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TObject.h"
#include "toshi/kernel/containers/TArray.h"
#include "toshi/kernel/containers/TMap.h"
#include "toshi/kernel/strings/TCStringPool.h"

class ADinoInfo;
class APositionArrow;
class ASaveData;
class PPropertyValue;

namespace Toshi
{
class TWString;
} // namespace Toshi

namespace jpog
{
struct MissionHelpers;
} // namespace jpog

namespace jpog::test
{
struct MissionAccess;
} // namespace jpog::test

// A mission that runs (SimJP.exe): the state of its script (AMissionFSM) and all functions that the scripts can call.
// Those get their arguments and the variables of the mission. Where an argument is a variable, it is the index of it.
class AMission : public Toshi::TObject, public Toshi::TNodeList<AMission>::TNode
{
	friend struct jpog::MissionHelpers;
	friend struct jpog::test::MissionAccess;
	friend class AMissionController; // registers the SysInternal functions

public:
	enum eMissionInfo : int // our names
	{
		MISSION_INFO_UNKNOWN,
		MISSION_INFO_BUDGET,
		MISSION_INFO_SAVE_STATE,
		MISSION_INFO_OBJECTIVES,
		MISSION_INFO_GIVE_RESEARCH
	};
	enum eMiniGame : int // our names
	{
		MINI_GAME_RANGER_ATTACK,
		MINI_GAME_SAFARI,
		MINI_GAME_RANGER_ATTACK_2 // the same as the first
	};
	enum eMissionDialog : int // our names
	{
		MISSION_DIALOG_MESSAGE,
		MISSION_DIALOG_INTRO,
		MISSION_DIALOG_VICTORY = 3,
		MISSION_DIALOG_FAILURE
	};

	explicit AMission(bool hasResumed = false);
	AMission(const AMission&) = delete;
	AMission& operator=(const AMission&) = delete;
	~AMission() override;

	Toshi::TClass& GetClass() const override;
	virtual bool IsSerialiseable();
	virtual bool Serialise(ASaveData& data);
	virtual bool Deserialise(ASaveData& data);

	bool HasResumed() { return m_bHasResumed; } // from a saved game
	AParams& GetVars() { return m_oVariables; }
	bool Create(AMissionFSM* machine); // runs the lines before the states
	bool Update();
	bool IsVictorious();

	static void TSTDCALL RegisterActionFunctions();

	static Toshi::TClass m_sClass;

	// Values and variables.
	AParam GetRandomFloat(const AParams& arguments, AParams& variables);
	AParam GetRandomInt(const AParams& arguments, AParams& variables);
	AParam AddImm(const AParams& arguments, AParams& variables);
	AParam Sub(const AParams& arguments, AParams& variables);
	AParam SubImm(const AParams& arguments, AParams& variables);
	AParam SubVarFromVar(const AParams& arguments, AParams& variables);
	AParam Clip(const AParams& arguments, AParams& variables);

	// Messages, which wait until the player has read them: true then.
	AParam SetMessageLocale(const AParams& arguments, AParams& variables);
	AParam SetMessageLocaleFormat(const AParams& arguments, AParams& variables);
	AParam SetMessageModelessLocale(const AParams& arguments, AParams& variables);
	AParam SetMessageModelessLocaleFormat(const AParams& arguments, AParams& variables);
	AParam ShowMessageConcat(const AParams& arguments, AParams& variables);
	AParam ShowLocaleMessageHint(const AParams& arguments, AParams& variables);
	AParam ShowMiniGameLocaleMessageHint(const AParams& arguments, AParams& variables);
	AParam ShowTutorialMessage(const AParams& arguments, AParams& variables);
	AParam ShowTutorialMessageNow(const AParams& arguments, AParams& variables);
	AParam ShowMissionIntro(const AParams& arguments, AParams& variables);
	AParam ShowMissionVictory(const AParams& arguments, AParams& variables);
	AParam ShowMissionFailure(const AParams& arguments, AParams& variables);
	AParam IsDisplayingHelpDialog(const AParams& arguments, AParams& variables);
	AParam SendMail(const AParams& arguments, AParams& variables);
	AParam RemoveAllMailMessages(const AParams& arguments, AParams& variables);

	// Dialogs and the menu.
	AParam ShowGameDialog(const AParams& arguments, AParams& variables);
	AParam ShowPhotoAlbumDialog(const AParams& arguments, AParams& variables);
	AParam ShowPhotoAnalyserDialog(const AParams& arguments, AParams& variables);
	AParam ShowObjectives(const AParams& arguments, AParams& variables);
	AParam ObjectivesClosed(const AParams& arguments, AParams& variables);
	AParam SaveOptions(const AParams& arguments, AParams& variables);
	AParam StartMenuFlash(const AParams& arguments, AParams& variables);
	AParam StopMenuFlash(const AParams& arguments, AParams& variables);

	// Objectives.
	AParam ShowObjectiveMessage(const AParams& arguments, AParams& variables);
	AParam ShowObjectiveTip(const AParams& arguments, AParams& variables);
	AParam SetObjectiveStatus(const AParams& arguments, AParams& variables);
	AParam GetObjectiveStatus(const AParams& arguments, AParams& variables);
	AParam NumCompleteObjectives(const AParams& arguments, AParams& variables);
	AParam SetMissionParameters(const AParams& arguments, AParams& variables);
	AParam SetObjectiveParameters(const AParams& arguments, AParams& variables);
	AParam SetObjectiveParametersFromVars(const AParams& arguments, AParams& variables);
	AParam SetMissionWon(const AParams& arguments, AParams& variables);
	AParam UnlockMission(const AParams& arguments, AParams& variables);

	// Hints.
	AParam SetHintFlag(const AParams& arguments, AParams& variables);
	AParam ClearHintFlag(const AParams& arguments, AParams& variables);
	AParam ShowNextHint(const AParams& arguments, AParams& variables);
	AParam HideHint(const AParams& arguments, AParams& variables);

	// Time.
	AParam StartTimer(const AParams& arguments, AParams& variables);
	AParam HasTimerElapsed(const AParams& arguments, AParams& variables);
	AParam EnableMissionTimer(const AParams& arguments, AParams& variables);
	AParam StartMissionTimer(const AParams& arguments, AParams& variables);
	AParam HasMissionTimerElapsed(const AParams& arguments, AParams& variables);
	AParam GetElapsedTime(const AParams& arguments, AParams& variables);

	// The weather.
	AParam SetWeatherFrequency(const AParams& arguments, AParams& variables);
	AParam SendWeather(const AParams& arguments, AParams& variables);
	AParam LockCurrentWeather(const AParams& arguments, AParams& variables);
	AParam RemoveTornados(const AParams& arguments, AParams& variables);

	// Cameras.
	AParam GetCamera(const AParams& arguments, AParams& variables);
	AParam CameraUpdated(const AParams& arguments, AParams& variables);
	AParam DemoCamera(const AParams& arguments, AParams& variables);
	AParam PlayTransition(const AParams& arguments, AParams& variables);

	// The state of the game.
	AParam SetGameState(const AParams& arguments, AParams& variables);
	AParam IsCurrentGameState(const AParams& arguments, AParams& variables);
	AParam NotCurrentGameState(const AParams& arguments, AParams& variables);
	AParam SetFeatureAllowed(const AParams& arguments, AParams& variables);
	AParam IsFeatureAvailable(const AParams& arguments, AParams& variables);

	// Dinosaurs.
	AParam SetupSpeciesArray(const AParams& arguments, AParams& variables);
	AParam SetupRequiredSpecies(const AParams& arguments, AParams& variables);
	AParam SpeciesExhibited(const AParams& arguments, AParams& variables);
	AParam GetDinoCount(const AParams& arguments, AParams& variables);
	AParam GetCarnivoreTypeCount(const AParams& arguments, AParams& variables);
	AParam GetHerbivoreTypeCount(const AParams& arguments, AParams& variables);
	AParam GetSpeciesCount(const AParams& arguments, AParams& variables);
	AParam GetDinoTypeCount(const AParams& arguments, AParams& variables);
	AParam GetDinoTypeCountInArea(const AParams& arguments, AParams& variables);
	AParam GetSickDinoCount(const AParams& arguments, AParams& variables);
	AParam GetEnragedDinoCount(const AParams& arguments, AParams& variables);
	AParam GetEscapedDinoCount(const AParams& arguments, AParams& variables);
	AParam SetDinoStress(const AParams& arguments, AParams& variables);
	AParam SetDinoLysineLevel(const AParams& arguments, AParams& variables);
	AParam CheckDinoLysineLevels(const AParams& arguments, AParams& variables);
	AParam SetAllCarnivoresHungry(const AParams& arguments, AParams& variables);
	AParam VaccinateAllDinosaurs(const AParams& arguments, AParams& variables);
	AParam SetDinoTypeToMissionMode(const AParams& arguments, AParams& variables);
	AParam SetDinoTypeToIdle(const AParams& arguments, AParams& variables);
	AParam SetRandomDinosToState(const AParams& arguments, AParams& variables);
	AParam SetRandomDinoToState(const AParams& arguments, AParams& variables);
	AParam IsSedated(const AParams& arguments, AParams& variables);
	AParam DisableDinoComatose(const AParams& arguments, AParams& variables);
	AParam SedateDinosOnTriggerArea(const AParams& arguments, AParams& variables);
	AParam DinoHunted(const AParams& arguments, AParams& variables);
	AParam MakeDinoEscape(const AParams& arguments, AParams& variables);
	AParam SetDiseaseLevel(const AParams& arguments, AParams& variables);

	// Research, DNA and fossils.
	AParam CurrentHatching(const AParams& arguments, AParams& variables);
	AParam SetDinoDNA(const AParams& arguments, AParams& variables);
	AParam SetAllSpeciesDinoDNA(const AParams& arguments, AParams& variables);
	AParam GetDinoDNA(const AParams& arguments, AParams& variables);
	AParam IsCurrentSequence(const AParams& arguments, AParams& variables);
	AParam IsCurrentResearch(const AParams& arguments, AParams& variables);
	AParam GetAllocatedFossilTeams(const AParams& arguments, AParams& variables);
	AParam IsCurrentHunt(const AParams& arguments, AParams& variables);
	AParam FossilsFound(const AParams& arguments, AParams& variables);
	AParam NumHatcheriesOperating(const AParams& arguments, AParams& variables);

	// Visitors.
	AParam GetVisitorFatalities(const AParams& arguments, AParams& variables);
	AParam CheckVisitorFatalities(const AParams& arguments, AParams& variables);
	AParam GetVisitorSatisfaction(const AParams& arguments, AParams& variables);
	AParam SetVisitorFlag(const AParams& arguments, AParams& variables);
	AParam SetAllVisitorFlags(const AParams& arguments, AParams& variables);
	AParam GetVisitorCount(const AParams& arguments, AParams& variables);
	AParam SendVisitors(const AParams& arguments, AParams& variables);
	AParam FindSpecialVisitor(const AParams& arguments, AParams& variables);
	AParam IsUnitBeingRescued(const AParams& arguments, AParams& variables);
	AParam IsUnitRescued(const AParams& arguments, AParams& variables);
	AParam ForceLeavePark(const AParams& arguments, AParams& variables);

	// The park.
	AParam GetCurrentProfit(const AParams& arguments, AParams& variables);
	AParam GetExperienceRating(const AParams& arguments, AParams& variables);
	AParam GetCurrentFunds(const AParams& arguments, AParams& variables);
	AParam SetEmergencyMode(const AParams& arguments, AParams& variables);
	AParam GetParkMode(const AParams& arguments, AParams& variables);
	AParam SetParkOpen(const AParams& arguments, AParams& variables);
	AParam OpenPark(const AParams& arguments, AParams& variables);
	AParam GetParkRating(const AParams& arguments, AParams& variables);
	AParam GetCleanerCount(const AParams& arguments, AParams& variables);
	AParam GetIngenCEO(const AParams& arguments, AParams& variables);
	AParam SetCPHIL(const AParams& arguments, AParams& variables);
	AParam GetStatistic(const AParams& arguments, AParams& variables);
	AParam AccumulateStatistic(const AParams& arguments, AParams& variables);
	AParam SetStatistic(const AParams& arguments, AParams& variables);
	AParam FencesUpgraded(const AParams& arguments, AParams& variables);
	AParam TreesPlanted(const AParams& arguments, AParams& variables);
	AParam FocusRequirementsMet(const AParams& arguments, AParams& variables);

	// Units and buildings.
	AParam UnitExists(const AParams& arguments, AParams& variables);
	AParam UnitQueried(const AParams& arguments, AParams& variables);
	AParam UnitSelected(const AParams& arguments, AParams& variables);
	AParam ClearUnitSelections(const AParams& arguments, AParams& variables);
	AParam SetUnitTypeSelectable(const AParams& arguments, AParams& variables);
	AParam FindUnitType(const AParams& arguments, AParams& variables);
	AParam SelectUnit(const AParams& arguments, AParams& variables);
	AParam IsUnitDead(const AParams& arguments, AParams& variables);
	AParam GetBuildingCount(const AParams& arguments, AParams& variables);
	AParam GetBuildingProximity(const AParams& arguments, AParams& variables);
	AParam SetBuildingDamage(const AParams& arguments, AParams& variables);
	AParam AttractionExisits(const AParams& arguments, AParams& variables);
	AParam CloseBuilding(const AParams& arguments, AParams& variables);
	AParam SetUnitUserControlEnable(const AParams& arguments, AParams& variables);
	AParam DinoLureEmitGasNow(const AParams& arguments, AParams& variables);
	AParam SetAvoidBeaconInstRecharge(const AParams& arguments, AParams& variables);
	AParam NumBeaconsOperating(const AParams& arguments, AParams& variables);

	// The arrow over a place.
	AParam SetBuildingArrowFront(const AParams& arguments, AParams& variables);
	AParam SetBuildingArrowTop(const AParams& arguments, AParams& variables);
	AParam RemoveBuildingArrow(const AParams& arguments, AParams& variables);
	AParam CheckArrowProximity(const AParams& arguments, AParams& variables);

	// Areas.
	AParam TriggerConditionMet(const AParams& arguments, AParams& variables);
	AParam SetAreaTriggerColour(const AParams& arguments, AParams& variables);
	AParam SetMusterTargetToAreaCentre(const AParams& arguments, AParams& variables);
	AParam SetMusterTarget(const AParams& arguments, AParams& variables);

	// Games in the car or the helicopter.
	AParam StartMiniGame(const AParams& arguments, AParams& variables);
	AParam EndMiniGame(const AParams& arguments, AParams& variables);
	AParam HasMiniGameEnded(const AParams& arguments, AParams& variables);
	AParam IsMiniGameUnitDestroyed(const AParams& arguments, AParams& variables);
	AParam RetrieveMiniGameUnitID(const AParams& arguments, AParams& variables);
	AParam AddMiniGameParam(const AParams& arguments, AParams& variables);
	AParam SetMiniGameParam(const AParams& arguments, AParams& variables);
	AParam ClearAllMiniGameParams(const AParams& arguments, AParams& variables);
	AParam SetCurrentMiniGameParamList(const AParams& arguments, AParams& variables);
	AParam SetDefaultMiniGameParamList(const AParams& arguments, AParams& variables);
	AParam SetGenericDestRadarTarget(const AParams& arguments, AParams& variables);
	AParam RemoveGenericDestRadarTarget(const AParams& arguments, AParams& variables);
	AParam IsCurrentTarget(const AParams& arguments, AParams& variables);

	// The safari's cars.
	AParam IsJeepAtDepot(const AParams& arguments, AParams& variables);
	AParam IsJeepDestroyed(const AParams& arguments, AParams& variables);
	AParam HasSafariJeepReturned(const AParams& arguments, AParams& variables);
	AParam SetAllSafariDepotsAutoSpawn(const AParams& arguments, AParams& variables);
	AParam ResetDeadJeeps(const AParams& arguments, AParams& variables);
	AParam FadeOutAndRespawnJeep(const AParams& arguments, AParams& variables);
	AParam SetJeepsAvailable(const AParams& arguments, AParams& variables);
	AParam SetJeepsRemaining(const AParams& arguments, AParams& variables);

	// Photos.
	AParam AddRequirement(const AParams& arguments, AParams& variables);
	AParam RemoveRequirement(const AParams& arguments, AParams& variables);
	AParam HasCompletedRequirement(const AParams& arguments, AParams& variables);
	AParam TakenPhotoOfDinosaur(const AParams& arguments, AParams& variables);
	AParam SetMaximumPhotos(const AParams& arguments, AParams& variables);
	AParam SetObjectiveScore(const AParams& arguments, AParams& variables);
	AParam GetPhotosAvailable(const AParams& arguments, AParams& variables);
	AParam GetPhotosUsed(const AParams& arguments, AParams& variables);
	AParam GetTotalPhotoScore(const AParams& arguments, AParams& variables);
	AParam ResetPhotoAlbum(const AParams& arguments, AParams& variables);
	AParam SetPhotoAnalyserParam(const AParams& arguments, AParams& variables);

	// Of the lines before the states and of comparisons (AMissionParser).
	AParam SysInternalInfoFn(const AParams& arguments, AParams& variables);
	AParam SysInternalSystemActiveFn(const AParams& arguments, AParams& variables);
	AParam SysInternalFeatureEnableFn(const AParams& arguments, AParams& variables);
	AParam SysInternalFeatureDisableFn(const AParams& arguments, AParams& variables);
	AParam SysInternalResearchDisableFn(const AParams& arguments, AParams& variables);
	AParam SysInternalMailDisableFn(const AParams& arguments, AParams& variables);
	AParam SysInternalFossilsEnableFn(const AParams& arguments, AParams& variables);
	AParam SysInternalSpawnMission(const AParams& arguments, AParams& variables);
	AParam SysInternalObjParamFn(const AParams& arguments, AParams& variables);
	AParam SysInternalMisParamFn(const AParams& arguments, AParams& variables);
	AParam SysInternalHintFn(const AParams& arguments, AParams& variables);
	AParam SysInternalHintObjFn(const AParams& arguments, AParams& variables);
	AParam SysInternalGetParamVarFn(const AParams& arguments, AParams& variables);
	AParam SysInternalGetParamOneFn(const AParams& arguments, AParams& variables);

private:
	struct HintInfo // our names
	{
		enum Text : int // of an objective
		{
			TEXT_NAME,
			TEXT_TIP,
			TEXT_DESCRIPTION
		};

		int m_iFlag = 0; // its bit in the enabled hints
		int m_iObjective = -1;
		Toshi::TLString m_oText; // without an objective
		Text m_eText = TEXT_NAME;
	};

	enum Flag : unsigned int // our names
	{
		FLAG_DIALOG_OPEN = 1,
		FLAG_DIALOG_CLOSED = 2, // a script function gives true once
		FLAG_SAFARI_RETURNED = 4,
		FLAG_MINI_GAME_ENDED = 8,
		FLAG_MINI_GAME_UNIT_DESTROYED = 0x10,
		FLAG_TRANSITION_RUNNING = 0x20,
		FLAG_TRANSITION_ENDED = 0x40,
		FLAG_RESPAWN_RUNNING = 0x80,
		FLAG_RESPAWN_ENDED = 0x100
	};

	static constexpr int TIMER_COUNT = 6;

	// The arguments of the script functions; our names.

	// Whether a message can open now. If not, the result says whether the player closed the last one since then: a
	// script calls the function until it gives true. Our name.
	bool DisplayDialog(const Toshi::TLString& heading, Toshi::TLString text);
	bool DisplayFaceDialog(const Toshi::TLString& heading, Toshi::TLString text, const Toshi::TCString& face,
	                       eMissionDialog dialog);
	void FormatMessageA(int first, const AParams& arguments, const AParams& variables, Toshi::TLString& text) const;
	void ParamToPropertyValue(const AParam& param, PPropertyValue& value) const;
	void ParamToString(const AParam& param, Toshi::TWString& text) const;
	void ShowHint(const HintInfo& hint);
	void PlayIntroVO();
	void PlayVictoryVO();
	void PlayFailureVO();
	AMiniGameState* CreateMiniGame(eMiniGame game, bool fadeIn);
	AUnit* FindUnit(const Toshi::TPCString& type) const; // the first one
	bool IsSpeciesInSet(int set, const ADinoInfo* species) const;
	bool AddPhotoRequirementDinosaur(const Toshi::TCString& species, const int& count);
	bool AddPhotoRequirementDinosaurInState(const Toshi::TCString& species, const Toshi::TCString& state,
	                                        const int& count);
	bool HasCompletedPhotoRequirements();
	bool IsPhotoRequirementMetDinosaur(const Toshi::TCString& species, const int& count);
	bool IsPhotoRequirementMetDinosaurInState(const Toshi::TCString& species, const Toshi::TCString& state,
	                                          const int& count);

	static bool TSTDCALL OnHelpInfo(AMission* mission, AMessagePopupState* popup,
	                                AMessagePopupState::ResponseEvent* event);
	static bool TSTDCALL OnTransitionEnd(AMission* mission, ADissolveState* dissolve,
	                                     ADissolveState::ADissolveEvent* event);
	static bool TSTDCALL OnCloseGameDialog(AMission* mission, AGameDialog* dialog, AGameDialog::DialogEvent* event);
	static bool TSTDCALL OnSteerEvent(AMission* mission, ASteer* steer, ASteer::SteerEvent* event);
	static bool TSTDCALL OnMiniGameEvent(AMission* mission, AMiniGameState* state,
	                                     AMiniGameState::MiniGameEvent* event);
	static bool TSTDCALL OnMiniGameControllerEvent(AMission* mission, AMiniGameController* controller,
	                                               AMiniGameController::MiniGameControllerEvent* event);
	static bool TSTDCALL OnDissolveEnd(AMission* mission, ADissolveState* dissolve,
	                                   ADissolveState::ADissolveEvent* event);

	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	static const Toshi::TCString sm_sMetAllPhotoRequirements;
	static const Toshi::TCString sm_sPhotoOfDinosaur;
	static const Toshi::TCString sm_sPhotoOfDinosaurInState;
	static const Toshi::TCString sm_sTakenPhotoOfDinosaur;
	static const Toshi::TCString sm_sTakenPhotoOfDinosaurInState;
	static const Toshi::TCString sm_sLastPhotoWasOfDinosaur;

	AMissionFSM* m_pMachine = nullptr; // the controller owns it
	AMissionFSMState* m_pState = nullptr;
	AParams m_oVariables;
	unsigned int m_uiFlags = 0;
	bool m_bHasResumed;
	float m_afTimers[TIMER_COUNT]; // seconds that are left
	float m_fMissionTimerEnd;      // in game time
	ATimeLeftHudElement m_oMissionTimer;
	int m_iEndReason = -1; // unused
	int m_iMiniGameParamList = -1;
	Toshi::TManagedPtr<AUnitProxy> m_pRadarTarget;
	bool m_bHasRadarTarget = false;
	APositionArrow* m_pArrow = nullptr;
	Toshi::TManagedPtr<AUnitProxy> m_pMiniGameUnit; // the car or the helicopter
	Toshi::TArray<HintInfo> m_oHints{10, 0};
	Toshi::TArray<HintInfo>::Iterator m_oCurrentHint{0, &m_oHints};
	unsigned int m_uiEnabledHints = 0;
	bool m_bIsHintVisible = false;
	bool m_bWasSaveAllowed = true; // before the transition
	bool m_bWasLoadAllowed = true;
	Toshi::TMap<Toshi::TPCString, APhotoAlbum::DinoImageState, Toshi::TPCString::Comparator> m_oPhotoStates{10};
	Toshi::TListener<AMission, AMessagePopupState, AMessagePopupState::ResponseEvent> m_oHelpListener;
	Toshi::TListener<AMission, ADissolveState, ADissolveState::ADissolveEvent> m_oTransitionListener;
	Toshi::TListener<AMission, AGameDialog, AGameDialog::DialogEvent> m_oDialogListener;
	Toshi::TListener<AMission, ASteer, ASteer::SteerEvent> m_oSteerListener;
	Toshi::TListener<AMission, AMiniGameState, AMiniGameState::MiniGameEvent> m_oMiniGameListener;
	Toshi::TListener<AMission, AMiniGameController, AMiniGameController::MiniGameControllerEvent> m_oControllerListener;
	Toshi::TListener<AMission, ADissolveState, ADissolveState::ADissolveEvent> m_oRespawnListener;
	AGUIMenuItem* m_apMenuItems[8]; // those that StartMenuFlash can show; the first four are of the park manager
};

namespace jpog
{

// What the script functions share.
struct MissionHelpers
{
	// The variable whose number is an argument.
	static int GetVarInt(const AParams& arguments, int index, const AParams& variables);
	static float GetVarFloat(const AParams& arguments, int index, const AParams& variables);
	static AUnit* GetVarUnit(const AParams& arguments, int index, const AParams& variables); // null if there is none

	static AGUIGameHUD& GetCurrentHUD();
	static bool CanOpenDialog(AMission& mission, bool& wasClosed); // wasClosed: the player has closed it
	static void OpenPopup(AMission& mission, AMessagePopupState* popup);
	static void SetMusterArrowTarget(AMission& mission, const Toshi::TVector2& position);
	static void SetJeepSetting(AMission& mission, const char* name, int count);
};

} // namespace jpog

JPOG_ASSERT_SIZE(AMission, 0x164);
