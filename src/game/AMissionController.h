#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/AMission.h"
#include "game/AMissionFSM.h"
#include "game/AMusicManager.h"
#include "game/AOptions.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TEvent.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/containers/TMap.h"
#include "toshi/kernel/containers/TNodeList.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TCStringPool.h"

namespace jpog::test
{
struct ParkManagerAccess;
struct MissionAccess;
} // namespace jpog::test

// Runs the missions (SimJP.exe), a task under ARootTask: the scripts from Data/Missions, which are listed in
// Missions.ini, and what the player has reached in them. Mission 0 is none: a free game.
class AMissionController : public Toshi::TTask
{
public:
	enum MissionFlag : unsigned int // our names
	{
		MISSION_ENABLED = 1,
		MISSION_OPEN = 2, // the player can play it
		MISSION_TUTORIAL = 4,
		MISSION_ACTION = 8,
		MISSION_SITE_B = 0x10,
		MISSION_COMPLETE = 0x20,
		MISSION_MUSTER = 0x40,
		MISSION_SAFARI = 0x80,
		MISSION_ATTACK = 0x100,
		MISSION_RESCUE = 0x200
	};

	AMissionController();
	AMissionController(const AMissionController&) = delete;
	AMissionController& operator=(const AMissionController&) = delete;
	~AMissionController() override;

	Toshi::TClass& GetClass() const override;
	bool OnCreate() override;
	bool OnUpdate(float deltaTime) override;
	void OnActivate() override;
	void OnDeactivate() override;
	void OnDestroy() override;
	virtual bool IsSerialiseable();
	virtual bool Serialise(ASaveData& data);
	virtual bool Deserialise(ASaveData& data);

	static AMissionController* TSTDCALL GetInstance() { return s_pInstance; }

	bool SerialiseOptions(AOptions& options); // which missions the player has reached
	bool DeserialiseOptions(AOptions& options);

	// All missions, by index.
	int GetNumMissions() const { return m_iNumMissions; }
	const Toshi::TLString& GetMissionName(int mission) const { return m_pMissions[mission].m_oName; }
	const Toshi::TLString& GetMissionDescription(int mission) const { return m_pMissions[mission].m_oDescription; }
	Toshi::TCString GetMissionFilename(int mission) const;    // of its island
	Toshi::TCString GetMissionPreviewName(int mission) const; // a material library
	int FindMissionForFilename(const Toshi::TCString& file);  // -1 if there is none
	int FindMissionForName(const Toshi::TLString& name);
	unsigned int GetMissionFlags(int mission) const;
	void SetMissionFlags(int mission, unsigned int flags);
	void SetMissionOpen(int mission) { m_puiFlags[mission] |= MISSION_OPEN; }
	void OpenAllMissions();
	// -1 for the current one.
	bool IsMissionEnabled(int mission) const { return HasFlag(mission, MISSION_ENABLED); }
	bool IsMissionOpen(int mission) const { return HasFlag(mission, MISSION_OPEN); }
	bool IsMissionTutorial(int mission) const { return HasFlag(mission, MISSION_TUTORIAL); }
	bool IsMissionAction(int mission) const { return HasFlag(mission, MISSION_ACTION); }
	bool IsMissionSiteB(int mission) const { return HasFlag(mission, MISSION_SITE_B); }
	bool IsMissionComplete(int mission) const { return HasFlag(mission, MISSION_COMPLETE); }
	bool IsMissionMuster(int mission) const { return HasFlag(mission, MISSION_MUSTER); }
	bool IsMissionSafari(int mission) const { return HasFlag(mission, MISSION_SAFARI); }
	bool IsMissionAttack(int mission) const { return HasFlag(mission, MISSION_ATTACK); }
	bool IsMissionRescue(int mission) const { return HasFlag(mission, MISSION_RESCUE); }
	void SetMissionComplete(int mission, bool isComplete);

	// The current mission.
	int GetMissionIndex() { return m_iCurrentMission; }
	bool IsMissionRunning() { return m_iCurrentMission != 0; }
	bool IsWorldBuilderGame();           // building a park, without a mission or in one that is about that
	bool HasResumed();                   // from a saved game
	bool SetCurrentMission(int mission); // ends the last one and reads its script
	bool StartCurrentMission(bool hasResumed);
	bool AddSubMission(const char* file); // runs with it
	bool EndCurrentMission();
	bool RestartCurrentMission(); // when it has ended
	bool PauseCurrentMission();   // does nothing
	void Pause(bool isPaused);    // its messages; counts
	static bool IsPaused() { return s_iPauseCount > 0; }
	void Flush(); // the objectives, messages and fossil grounds
	const Toshi::TLString& GetCurMissionName() const { return m_pMissions[m_iCurrentMission].m_oName; }
	Toshi::TLString GetCurMissionIntroMsg() const { return m_oIntroMessage; }
	Toshi::TLString GetCurMissionVictoryMsg() const { return m_oVictoryMessage; }
	Toshi::TLString GetCurMissionFailureMsg() const { return m_oFailureMessage; }
	void SetMissionParameters(int count, PPropertyValue* values); // makes the message at the start
	AMusic::MUSICID GetFlybyMusic();

	int GetObjectiveCount() const { return m_iObjectiveCount; }
	void SetObjectiveCount(int count); // also gets their texts
	bool IsObjectiveComplete(int objective) const;
	void SetObjectiveStatus(int objective, bool isComplete);
	void SetObjectiveParameters(int objective, int count, PPropertyValue* values); // for the tags in the texts
	Toshi::TLString GetObjectiveName(int objective);
	Toshi::TLString GetObjectiveTip(int objective);
	Toshi::TLString GetObjectiveDescription(int objective, int index);

	bool IsFossilGroundUnlocked(const Toshi::TPCString& ground);
	void UnlockFossilGround(const Toshi::TPCString& ground);
	void ClearFossilGrounds();

	// What scripts can call. Null if there is no such function or script.
	AMissionFnMap* RegisterMissionActionFn(const char* name, const AMissionFnPtrWrapper& function);
	AMissionFnMap* GetFunctionMap(const char* name);
	AMissionFSM* GetFSM(const char* name);
	AMissionFSM* GetMissionFSM(int mission);

	static Toshi::TClass m_sClass;

private:
	friend class AMission; // reads the pause count
	friend struct jpog::test::ParkManagerAccess;
	friend struct jpog::test::MissionAccess;

	struct MissionInfo // our name
	{
		Toshi::TLString m_oName;
		Toshi::TLString m_oDescription;
		Toshi::TCString m_sFile;
	};

	struct AObjectiveInfo
	{
		static constexpr int DESCRIPTION_COUNT = 5;
		static constexpr int VALUE_COUNT = 4;

		bool m_bIsComplete = false;
		int m_iDescriptions = 0;
		// The names of the texts.
		Toshi::TPCString m_sName;
		Toshi::TPCString m_asDescriptions[DESCRIPTION_COUNT];
		Toshi::TPCString m_sTip;
		// The texts with the values.
		Toshi::TLString m_oName;
		Toshi::TLString m_aoDescriptions[DESCRIPTION_COUNT];
		Toshi::TLString m_oTip;
		bool m_bHasValues = false;
		int m_iValues = 0;
		PPropertyValue m_aoValues[VALUE_COUNT];
	};

	static const float s_cfTrackWait;
	static const int s_ciNumActionMissions;
	static const int s_ciNumNormalMissions;
	static const int s_ciTracksPerMission;
	static int s_iPauseCount;
	static AMissionController* s_pInstance;

	static bool TSTDCALL OnOptionLoad(AMissionController* controller, AOptions* options, AOptionLoadEvent* event);
	static Toshi::TObject* TSTDCALL CreateObject();
	static Toshi::TObject* TSTDCALL CreateObjectInPlace(void* memory);
	static void TSTDCALL InitialiseStatic();
	static void TSTDCALL DeinitialiseStatic();

	bool HasFlag(int mission, MissionFlag flag) const; // our name; false without a current mission
	bool LoadMission(const Toshi::TCString& path);
	bool LoadMissionsList();
	bool RegisterInternalFunctions();
	Toshi::TPCString FindObjectiveName(int objective);
	Toshi::TPCString FindObjectiveTip(int objective);
	void RefreshObjectiveStrings(AObjectiveInfo& objective);
	// Our names.
	Toshi::TCString GetTextName(const char* suffix) const; // "Mission_", the current mission's file and a suffix
	void PlayActionMusic(float deltaTime);
	void OnLastMissionEnded(int mission, bool isAction, const Toshi::TLString& name);
	AMission* AddMission(AMissionFSM* machine, bool hasResumed);

	int m_iCurrentMission = 0;
	Toshi::TNodeList<AMission> m_oRunning; // the current one and its sub missions
	Toshi::TNodeList<AMissionFnMap> m_oFunctions;
	Toshi::TNodeList<AMissionFSM> m_oMachines;
	Toshi::TLString m_oIntroMessage;
	int m_i5C = 0; // unused
	Toshi::TLString m_oVictoryMessage;
	Toshi::TLString m_oFailureMessage;
	int m_iNumMissions = 0;
	MissionInfo* m_pMissions = nullptr;
	int m_iObjectiveCount = 0;
	AObjectiveInfo* m_pObjectives = nullptr;
	unsigned int* m_puiFlags = nullptr;
	Toshi::TMap<Toshi::TPCString, bool, Toshi::TPCString::Comparator> m_oUnlockedGrounds{10};
	bool m_bRestart = false;
	int m_iNextTrack = 1; // of an action mission
	float m_fTrackWait = 0.0f;
	bool m_bHasMusicStarted = false;
	Toshi::TListener<AMissionController, AOptions, AOptionLoadEvent> m_oOptionListener;
};

JPOG_ASSERT_SIZE(AMissionController, 0xB0);
