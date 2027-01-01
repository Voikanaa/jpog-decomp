#include "game/AMissionController.h"

#include "game/AFeatureInfo.h"
#include "game/AGUIMenu.h"
#include "game/AGUISystem.h"
#include "game/ALocale.h"
#include "game/AMissionParser.h"
#include "game/AParkManager.h"
#include "game/APlayerInfo.h"
#include "game/ARootStateController.h"
#include "game/ASaveData.h"
#include "game/ASoundManager.h"
#include "game/AToolbarHudElement.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "pguicore/PGUIMenuBar.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyReader.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

#include <memory>
#include <vector>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TLString;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;

namespace jpog
{

struct MissionProgress
{
	static bool HasFlag(const AMissionController& missions, int mission,
	                    AMissionController::MissionFlag flag); // false without a current mission
	// "Mission_", the current mission's file and a suffix.
	static TCString GetTextName(const AMissionController& missions, const char* suffix);
	static void PlayActionMusic(AMissionController& missions, float deltaTime);
	static void OnLastMissionEnded(AMissionController& missions, int mission, bool isAction, const TLString& name);
	static AMission* AddMission(AMissionController& missions, AMissionFSM* machine, bool hasResumed);
};

} // namespace jpog

JPOG_DEFINE_CLASS_WITH_VERSION(AMissionController, Toshi::TTask, 0x40000)

namespace
{

constexpr const char* MISSION_DIRECTORY = "Data/Missions/";
constexpr int FILE_EXTENSION_LENGTH = 4;
constexpr int CHEAT_SITE_B = 14;

constexpr int MUSIC_NORMAL_MISSION = 26;

} // namespace

const AMusic::MUSICID AMissionController::s_aMissionMusic[][5] = {
    {static_cast<AMusic::MUSICID>(26), static_cast<AMusic::MUSICID>(17), AMusic::MUSICID_NONE, AMusic::MUSICID_NONE,
     AMusic::MUSICID_NONE},
    {static_cast<AMusic::MUSICID>(23), static_cast<AMusic::MUSICID>(10), static_cast<AMusic::MUSICID>(14),
     AMusic::MUSICID_NONE, AMusic::MUSICID_NONE},
    {static_cast<AMusic::MUSICID>(26), static_cast<AMusic::MUSICID>(25), AMusic::MUSICID_NONE, AMusic::MUSICID_NONE,
     AMusic::MUSICID_NONE},
    {static_cast<AMusic::MUSICID>(27), static_cast<AMusic::MUSICID>(17), AMusic::MUSICID_NONE, AMusic::MUSICID_NONE,
     AMusic::MUSICID_NONE},
    {static_cast<AMusic::MUSICID>(16), static_cast<AMusic::MUSICID>(13), static_cast<AMusic::MUSICID>(25),
     AMusic::MUSICID_NONE, AMusic::MUSICID_NONE},
    {static_cast<AMusic::MUSICID>(22), static_cast<AMusic::MUSICID>(17), static_cast<AMusic::MUSICID>(25),
     static_cast<AMusic::MUSICID>(13), static_cast<AMusic::MUSICID>(14)},
    {static_cast<AMusic::MUSICID>(16), static_cast<AMusic::MUSICID>(17), static_cast<AMusic::MUSICID>(25),
     AMusic::MUSICID_NONE, AMusic::MUSICID_NONE},
    {static_cast<AMusic::MUSICID>(27), static_cast<AMusic::MUSICID>(10), static_cast<AMusic::MUSICID>(25),
     AMusic::MUSICID_NONE, AMusic::MUSICID_NONE},
    {static_cast<AMusic::MUSICID>(27), static_cast<AMusic::MUSICID>(25), AMusic::MUSICID_NONE, AMusic::MUSICID_NONE,
     AMusic::MUSICID_NONE},
    {static_cast<AMusic::MUSICID>(26), static_cast<AMusic::MUSICID>(17), AMusic::MUSICID_NONE, AMusic::MUSICID_NONE,
     AMusic::MUSICID_NONE},
};
const float AMissionController::s_cfTrackWait = 4.0f;
const int AMissionController::s_ciNumActionMissions = 10;
const int AMissionController::s_ciNumNormalMissions = 10;
const int AMissionController::s_ciTracksPerMission = 5;
int AMissionController::s_iPauseCount = 0;
AMissionController* AMissionController::s_pInstance = nullptr;

AMissionController::AMissionController()
{
	s_pInstance = this;
}

AMissionController::~AMissionController()
{
	delete[] m_pObjectives;
	delete[] m_puiFlags;
	delete[] m_pMissions;
	// The missions use the machines.
	m_oRunning.DeleteAll();
	if (s_pInstance == this)
		s_pInstance = nullptr; // the original keeps it
}

bool AMissionController::OnCreate()
{
	RegisterInternalFunctions();
	AMission::RegisterActionFunctions();
	m_oOptionListener.Connect(AOptions::GetOptions()->GetOptionLoadEmitter(), this, OnOptionLoad, 0);
	LoadMissionsList();
	return TTask::OnCreate();
}

void AMissionController::OnDestroy()
{
	AOptions& options = *AOptions::GetOptions();
	SerialiseOptions(options);
	options.SaveOptions();
	m_oOptionListener.Disconnect();
}

void AMissionController::OnActivate()
{
}

void AMissionController::OnDeactivate()
{
}

bool AMissionController::OnUpdate(float deltaTime)
{
	if (m_oRunning.Count() > 0)
	{
		const int current = m_iCurrentMission;
		TLString name;
		bool wasAction = false;
		AMission* mission = m_oRunning.Begin();
		while (mission != m_oRunning.End())
		{
			AMission* next = mission->Next();
			mission->Update();
			if (mission->IsVictorious())
			{
				name = GetCurMissionName();
				wasAction = IsMissionAction(-1);
				// Deletes all of them; the original goes on with the next one.
				EndCurrentMission();
				break;
			}
			mission = next;
		}
		if (m_oRunning.Count() == 0)
		{
			jpog::MissionProgress::OnLastMissionEnded(*this, current, wasAction, name);
			return false;
		}
	}
	jpog::MissionProgress::PlayActionMusic(*this, deltaTime);
	return true;
}

void jpog::MissionProgress::OnLastMissionEnded(AMissionController& missions, int mission, bool isAction,
                                               const TLString& name)
{
	ARootStateController& states = jpog::GetRootStateController();
	ASoundManager::GetInstance()->StopAllSounds();
	states.GetCurrentGameState().ReturnToFrontEnd();
	if (!missions.m_bRestart)
	{
		// The credits follow the last ones.
		Toshi::TLocale& locale = *TSystem::GetLocale();
		if (name != locale.Get("Mission_Safari4") && name != locale.Get("Mission_StrmIsld"))
			states.GetCurrentGameState().TransferControl(jpog::CreateScenarioState(isAction));
		return;
	}
	missions.m_bRestart = false;
	ASoundManager::GetInstance()->StopAllSounds();
	AMusicManager::GetInstance()->StopAllMusic(AMusicManager::s_cfFadeLength);
	jpog::ResetForNewGame();
	jpog::SetParkVisible(false);
	jpog::SetNewPark(false);
	missions.SetCurrentMission(mission);
	states.GetCurrentGameState().TransferControl(jpog::CreateDefaultState());
}

void jpog::MissionProgress::PlayActionMusic(AMissionController& missions, float deltaTime)
{
	const int index = missions.m_iCurrentMission - AMissionController::s_ciNumNormalMissions;
	// The original doesn't check the index.
	if (!missions.IsMissionAction(-1) || missions.m_iNextTrack >= AMissionController::s_ciTracksPerMission ||
	    index < 0 || index >= AMissionController::s_ciNumActionMissions)
		return;
	AMusicManager& music = *AMusicManager::GetInstance();
	const AMusic::MUSICID* tracks = AMissionController::s_aMissionMusic[index];
	if (!missions.m_bHasMusicStarted && tracks[0] == music.GetCurrentTrack())
		missions.m_bHasMusicStarted = true;
	if (!missions.m_bHasMusicStarted || tracks[missions.m_iNextTrack] == AMusic::MUSICID_NONE ||
	    music.GetCurrentTrack() != AMusic::MUSICID_NONE)
		return;
	missions.m_fTrackWait -= deltaTime;
	if (missions.m_fTrackWait >= 0.0f)
		return;
	const bool isLast = missions.m_iNextTrack == AMissionController::s_ciTracksPerMission - 1 ||
	                    tracks[missions.m_iNextTrack + 1] == AMusic::MUSICID_NONE;
	music.PlayTrack(tracks[missions.m_iNextTrack],
	                isLast ? static_cast<unsigned int>(AMusicManager::FLAG_AMBIENT_AFTER) : 0u,
	                AMusicManager::s_cfFadeLength, true);
	missions.m_fTrackWait = AMissionController::s_cfTrackWait;
	++missions.m_iNextTrack;
}

AMusic::MUSICID AMissionController::GetFlybyMusic()
{
	int track = AMusic::MUSICID_NONE;
	if (m_iCurrentMission > 0)
	{
		const int index = m_iCurrentMission - s_ciNumNormalMissions;
		if (index < 0)
			track = MUSIC_NORMAL_MISSION;
		else if (index < s_ciNumActionMissions) // the original doesn't check it
			track = s_aMissionMusic[index][0];
	}
	return static_cast<AMusic::MUSICID>(track);
}

bool AMissionController::IsSerialiseable()
{
	return true;
}

bool AMissionController::Serialise(ASaveData& data)
{
	std::vector<unsigned int> flags(static_cast<std::size_t>(m_iNumMissions), 0u);
	if (!AParkManager::GetParkManager()->SaveAsMission())
		flags.assign(m_puiFlags, m_puiFlags + m_iNumMissions);
	data.PutValue("StatusFlags", flags.data(), m_iNumMissions);
	const int count = m_oRunning.Count();
	data.PutValue("SubMissionCount", count);
	if (count <= 0)
		return true;

	data.PutValue("CurrentMission", m_iCurrentMission);
	data.StartSubSection("CurrentMissionInfo");
	data.PutValue("ObjectiveCount", m_iObjectiveCount);
	const auto isComplete = std::make_unique<bool[]>(static_cast<std::size_t>(m_iObjectiveCount));
	for (int i = 0; i < m_iObjectiveCount; ++i)
		isComplete[i] = m_pObjectives[i].m_bIsComplete;
	data.PutValue("ObjectivesStatus", isComplete.get(), m_iObjectiveCount);
	data.EndSubSection("CurrentMissionInfo");

	data.StartSubSection("SubMissions");
	for (AMission* mission = m_oRunning.Begin(); mission != m_oRunning.End(); mission = mission->Next())
	{
		data.StartSubSection(mission->GetClass().GetName());
		mission->Serialise(data);
		data.EndSubSection(mission->GetClass().GetName());
	}
	data.EndSubSection("SubMissions");
	return true;
}

bool AMissionController::Deserialise(ASaveData& data)
{
	constexpr unsigned int KEPT_FLAGS = MISSION_OPEN | MISSION_COMPLETE;
	const int version = data.GetClassVersionMajor(m_sClass);
	// The original reads them as int.
	std::vector<int> flags(static_cast<std::size_t>(m_iNumMissions), 0);
	int flagCount = 0;
	if (version < 2)
	{
		data.GetValue("StatusFlags", flags.data(), m_iNumMissions, flagCount);
		for (int i = 0; i < flagCount; ++i)
			m_puiFlags[i] = static_cast<unsigned int>(flags[i]);
	}
	if (version > 3)
	{
		data.GetValue("StatusFlags", flags.data(), m_iNumMissions, flagCount);
		for (int i = 0; i < flagCount; ++i)
			m_puiFlags[i] |= static_cast<unsigned int>(flags[i]) & KEPT_FLAGS;
	}
	int count = 0;
	data.GetValue("SubMissionCount", count);
	if (count > 0)
	{
		data.GetValue("CurrentMission", m_iCurrentMission);
		data.StartSubSection("CurrentMissionInfo");
		int objectives = 0;
		data.GetValue("ObjectiveCount", objectives);
		SetObjectiveCount(objectives);
		const auto isComplete = std::make_unique<bool[]>(static_cast<std::size_t>(objectives));
		data.GetValue("ObjectivesStatus", isComplete.get(), m_iObjectiveCount);
		for (int i = 0; i < objectives; ++i)
		{
			m_pObjectives[i].m_bIsComplete = isComplete[i];
			m_pObjectives[i].m_bHasValues = false;
		}
		data.EndSubSection("CurrentMissionInfo");

		SetCurrentMission(m_iCurrentMission);
		StartCurrentMission(true);
		data.StartSubSection("SubMissions");
		for (AMission* mission = m_oRunning.Begin(); mission != m_oRunning.End(); mission = mission->Next())
		{
			data.StartSubSection(mission->GetClass().GetName());
			mission->Deserialise(data);
			data.EndSubSection(mission->GetClass().GetName());
		}
		data.EndSubSection("SubMissions");
	}

	// Site B has no actions such as closing the park.
	AGUISystem* gui = AGUISystem::GetGUISystem();
	if (!gui)
		return true; // the original doesn't check these
	Toshi::TCStringPool& pool = *TSystem::GetCStringPool();
	auto* toolbar = static_cast<AToolbarHudElement*>(gui->FindHudElement(&AToolbarHudElement::m_sClass));
	AGUIMenuItem* menu = gui->GetMenu()->FindItemByCommand(pool.Get("ParkManager_Toolbar"), true);
	if (AGUIMenuItem* actions = menu ? menu->FindChildItem(pool.Get("Actions"), true) : nullptr)
		actions->SetState(Toshi::TGUIWidget::STATE_ENABLED, !IsMissionSiteB(-1));
	if (toolbar)
		toolbar->GetMenuBar()->UpdateMenu();
	return true;
}

bool AMissionController::SerialiseOptions(AOptions& options)
{
	if (m_puiFlags)
	{
		options.PutOption("NumOfMissions", m_iNumMissions);
		options.PutOption("MissionFlags", m_puiFlags, m_iNumMissions);
	}
	return true;
}

bool AMissionController::DeserialiseOptions(AOptions& options)
{
	// The original takes the number from the options, however many missions there are.
	int count = 0;
	if (options.GetOption("NumOfMissions", count) && count == m_iNumMissions)
		options.GetOption("MissionFlags", m_puiFlags, m_iNumMissions);
	return true;
}

bool AMissionController::OnOptionLoad(AMissionController* controller, AOptions* options, AOptionLoadEvent*)
{
	controller->DeserialiseOptions(*options);
	controller->SerialiseOptions(*options);
	return true;
}

bool AMissionController::LoadMissionsList()
{
	Toshi::TCStringPool& pool = *TSystem::GetCStringPool();
	PPropertyReader reader;
	PProperties properties;
	if (!reader.Load(TCString(MISSION_DIRECTORY) + "Missions.ini", properties))
		return false;
	const auto getArray = [&](const char* name, const TClass* type) -> const Toshi::TArray<PPropertyValue>*
	{
		const PPropertyValue* value = properties.GetProperty(pool.Get(name));
		const PPropertyValueArray* array = value ? value->GetArray() : nullptr;
		return array && array->CanBeTypeArray(type, -1) ? &array->GetValues() : nullptr;
	};

	const auto* names = getArray("MissionNames", PPropertyValue::TYPE_TLSTRING);
	if (!names)
		return false;
	m_iNumMissions = names->GetNumElements();
	delete[] m_pMissions; // the original has one list only
	m_pMissions = new MissionInfo[static_cast<std::size_t>(m_iNumMissions)];
	// The original doesn't check that the lists have the same length.
	for (int i = 0; i < m_iNumMissions; ++i)
		m_pMissions[i].m_oName = (*names)[i].GetTLString();
	const auto* files = getArray("MissionFiles", PPropertyValue::TYPE_TPCSTRING);
	if (!files || files->GetNumElements() < m_iNumMissions)
		return false;
	for (int i = 0; i < m_iNumMissions; ++i)
		m_pMissions[i].m_sFile = (*files)[i].GetTPCString().GetCString();
	const auto* descriptions = getArray("MissionDescriptions", PPropertyValue::TYPE_TLSTRING);
	if (!descriptions || descriptions->GetNumElements() < m_iNumMissions)
		return false;
	for (int i = 0; i < m_iNumMissions; ++i)
		m_pMissions[i].m_oDescription = (*descriptions)[i].GetTLString();
	const auto* flags = getArray("MissionFlags", PPropertyValue::TYPE_INT);
	if (!flags || flags->GetNumElements() < m_iNumMissions)
		return false;
	delete[] m_puiFlags;
	m_puiFlags = new unsigned int[static_cast<std::size_t>(m_iNumMissions)];
	for (int i = 0; i < m_iNumMissions; ++i)
		m_puiFlags[i] = (*flags)[i].GetUINT32();
	return true;
}

TCString AMissionController::GetMissionFilename(int mission) const
{
	return TCString("Data/Missions/Islands/") + m_pMissions[mission].m_sFile;
}

TCString AMissionController::GetMissionPreviewName(int mission) const
{
	const TCString& file = m_pMissions[mission].m_sFile;
	return TCString("Data/Matlibs/bkg_") + file.Mid(0, file.Length() - FILE_EXTENSION_LENGTH) + ".tml";
}

int AMissionController::FindMissionForFilename(const TCString& file)
{
	for (int i = 0; i < m_iNumMissions; ++i)
	{
		if (m_pMissions[i].m_sFile.CompareNoCase(file.GetString(0), -1) == 0)
			return i;
	}
	return -1;
}

int AMissionController::FindMissionForName(const TLString& name)
{
	for (int i = 0; i < m_iNumMissions; ++i)
	{
		if (m_pMissions[i].m_oName == name)
			return i;
	}
	return -1;
}

unsigned int AMissionController::GetMissionFlags(int mission) const
{
	return mission < m_iNumMissions ? m_puiFlags[mission] : 0;
}

void AMissionController::SetMissionFlags(int mission, unsigned int flags)
{
	if (mission < m_iNumMissions)
		m_puiFlags[mission] = flags;
}

void AMissionController::OpenAllMissions()
{
	for (int i = 0; i < m_iNumMissions; ++i)
		SetMissionOpen(i);
}

bool jpog::MissionProgress::HasFlag(const AMissionController& missions, int mission,
                                    AMissionController::MissionFlag flag)
{
	if (mission < 0)
		mission = missions.m_iCurrentMission;
	else
		return (missions.m_puiFlags[mission] & flag) != 0;
	return mission > 0 && (missions.m_puiFlags[mission] & flag) != 0;
}

bool AMissionController::IsMissionEnabled(int mission) const
{
	return jpog::MissionProgress::HasFlag(*this, mission, MISSION_ENABLED);
}

bool AMissionController::IsMissionOpen(int mission) const
{
	return jpog::MissionProgress::HasFlag(*this, mission, MISSION_OPEN);
}

bool AMissionController::IsMissionTutorial(int mission) const
{
	return jpog::MissionProgress::HasFlag(*this, mission, MISSION_TUTORIAL);
}

bool AMissionController::IsMissionAction(int mission) const
{
	return jpog::MissionProgress::HasFlag(*this, mission, MISSION_ACTION);
}

bool AMissionController::IsMissionSiteB(int mission) const
{
	return jpog::MissionProgress::HasFlag(*this, mission, MISSION_SITE_B);
}

bool AMissionController::IsMissionComplete(int mission) const
{
	return jpog::MissionProgress::HasFlag(*this, mission, MISSION_COMPLETE);
}

bool AMissionController::IsMissionMuster(int mission) const
{
	return jpog::MissionProgress::HasFlag(*this, mission, MISSION_MUSTER);
}

bool AMissionController::IsMissionSafari(int mission) const
{
	return jpog::MissionProgress::HasFlag(*this, mission, MISSION_SAFARI);
}

bool AMissionController::IsMissionAttack(int mission) const
{
	return jpog::MissionProgress::HasFlag(*this, mission, MISSION_ATTACK);
}

bool AMissionController::IsMissionRescue(int mission) const
{
	return jpog::MissionProgress::HasFlag(*this, mission, MISSION_RESCUE);
}

int AMissionController::GetNumMissions() const
{
	return m_iNumMissions;
}

const TLString& AMissionController::GetMissionName(int mission) const
{
	return m_pMissions[mission].m_oName;
}

const TLString& AMissionController::GetMissionDescription(int mission) const
{
	return m_pMissions[mission].m_oDescription;
}

bool AMissionController::IsMissionRunning()
{
	return m_iCurrentMission != 0;
}

bool AMissionController::IsPaused()
{
	return s_iPauseCount > 0;
}

void AMissionController::SetMissionComplete(int mission, bool isComplete)
{
	if (mission < 0)
		mission = m_iCurrentMission > 0 ? m_iCurrentMission : 0;
	if (isComplete)
		m_puiFlags[mission] |= MISSION_COMPLETE;
	else
		m_puiFlags[mission] &= ~static_cast<unsigned int>(MISSION_COMPLETE);
	// Quirk `mission-safari-open`: also if it isn't complete.
	if (GetCurMissionName() == TSystem::GetLocale()->Get("Mission_Safari4"))
		SetMissionOpen(m_iNumMissions - 1);
}

bool AMissionController::IsWorldBuilderGame()
{
	return m_iCurrentMission == 0 || (!IsMissionTutorial(m_iCurrentMission) && !IsMissionAction(m_iCurrentMission));
}

bool AMissionController::HasResumed()
{
	return m_iCurrentMission > 0 && !m_oRunning.IsEmpty() && m_oRunning.Begin()->HasResumed();
}

bool AMissionController::SetCurrentMission(int mission)
{
	m_bRestart = false;
	EndCurrentMission();
	m_iCurrentMission = mission;
	return LoadMission(TCString(MISSION_DIRECTORY) + m_pMissions[mission].m_sFile);
}

AMission* jpog::MissionProgress::AddMission(AMissionController& missions, AMissionFSM* machine, bool hasResumed)
{
	auto* mission = new AMission(hasResumed);
	mission->Create(machine);
	missions.m_oRunning.InsertTail(mission);
	return mission;
}

bool AMissionController::StartCurrentMission(bool hasResumed)
{
	AMissionFSM* machine = GetMissionFSM(m_iCurrentMission);
	if (!machine)
		return false;
	jpog::MissionProgress::AddMission(*this, machine, hasResumed);
	Toshi::TLocale& locale = *TSystem::GetLocale();
	m_oVictoryMessage = locale.Get(jpog::MissionProgress::GetTextName(*this, "_V").GetString(0));
	m_oFailureMessage = locale.Get(jpog::MissionProgress::GetTextName(*this, "_F").GetString(0));

	const bool isSiteB = IsMissionSiteB(-1);
	Toshi::TCStringPool& pool = *TSystem::GetCStringPool();
	AFeatureInfo& features = jpog::GetFeatureInfo();
	if (!IsMissionAction(-1) && !isSiteB)
		features.SetFeatureAllowed(pool.Get("AHeadOfficeObjectivesDialog"), true);
	else
		features.SetFeatureAllowed(pool.Get("AHeadOfficePerformanceDialog"), false);
	AParkManager::GetPlayerInfo()->SetMoneySystemEnabled(!isSiteB);
	if (isSiteB)
		jpog::ActivateCheat(CHEAT_SITE_B);
	return true;
}

bool AMissionController::EndCurrentMission()
{
	m_iCurrentMission = 0;
	m_oRunning.DeleteAll();
	m_oMachines.DeleteAll();
	m_bHasMusicStarted = false;
	m_fTrackWait = 0.0f;
	m_iNextTrack = 1;
	return true;
}

bool AMissionController::RestartCurrentMission()
{
	m_bRestart = true;
	return true;
}

bool AMissionController::PauseCurrentMission()
{
	return true;
}

void AMissionController::Pause(bool isPaused)
{
	if (isPaused)
		++s_iPauseCount;
	else if (s_iPauseCount > 0)
		--s_iPauseCount;
}

bool AMissionController::AddSubMission(const char* file)
{
	const TCString path = TCString(MISSION_DIRECTORY) + file;
	if (!LoadMission(path))
		return false;
	// Quirk `mission-sub-path`: the script is found if its name is the same as its path.
	AMissionFSM* machine = GetFSM(path.GetString(0));
	if (!machine)
		return false;
	jpog::MissionProgress::AddMission(*this, machine, false);
	return true;
}

void AMissionController::Flush()
{
	delete[] m_pObjectives;
	m_pObjectives = nullptr;
	m_iObjectiveCount = 0;
	m_oIntroMessage = TLString();
	m_oVictoryMessage = TLString();
	m_oFailureMessage = TLString();
	ClearFossilGrounds();
	s_iPauseCount = 0;
}

TCString jpog::MissionProgress::GetTextName(const AMissionController& missions, const char* suffix)
{
	const TCString& file = missions.m_pMissions[missions.m_iCurrentMission].m_sFile;
	return TCString("Mission_") + file.Mid(0, file.Length() - FILE_EXTENSION_LENGTH) + suffix;
}

void AMissionController::SetMissionParameters(int count, PPropertyValue* values)
{
	m_oIntroMessage = ALocale::FormatTags(
	    TSystem::GetLocale()->Get(jpog::MissionProgress::GetTextName(*this, "_I").GetString(0)), count, values);
}

bool AMissionController::IsObjectiveComplete(int objective) const
{
	return m_pObjectives && objective < m_iObjectiveCount && m_pObjectives[objective].m_bIsComplete;
}

void AMissionController::SetObjectiveStatus(int objective, bool isComplete)
{
	// Quirk `mission-third-objective`: the script of the third ranger attack sets a third objective, but has two. The
	// original writes behind the list then, which can destroy anything; here it does nothing.
	if (m_pObjectives && objective < m_iObjectiveCount)
		m_pObjectives[objective].m_bIsComplete = isComplete;
}

int AMissionController::GetObjectiveCount() const
{
	return m_iObjectiveCount;
}

void AMissionController::SetObjectiveCount(int count)
{
	m_iObjectiveCount = count;
	delete[] m_pObjectives;
	m_pObjectives = new AObjectiveInfo[static_cast<std::size_t>(count)];
	Toshi::TLocale& locale = *TSystem::GetLocale();
	Toshi::TCStringPool& pool = *TSystem::GetCStringPool();
	for (int i = 0; i < count; ++i)
	{
		AObjectiveInfo& objective = m_pObjectives[i];
		objective.m_sName = FindObjectiveName(i);
		objective.m_sTip = FindObjectiveTip(i);
		objective.m_oName = locale.Get(objective.m_sName);
		objective.m_oTip = locale.Get(objective.m_sTip);

		const auto addDescription = [&](const TCString& name)
		{
			objective.m_asDescriptions[objective.m_iDescriptions] = pool.Get(name);
			objective.m_aoDescriptions[objective.m_iDescriptions] = locale.Get(name.GetString(0));
			++objective.m_iDescriptions;
		};
		// One text, or numbered ones.
		TCString name;
		name.Format("%s_OD%d", jpog::MissionProgress::GetTextName(*this, "").GetString(0), i + 1);
		if (pool.IsPresent(name))
		{
			addDescription(name);
			continue;
		}
		while (objective.m_iDescriptions < AObjectiveInfo::DESCRIPTION_COUNT) // the original doesn't check that
		{
			TCString numbered;
			numbered.Format("%s_%d", name.GetString(0), objective.m_iDescriptions + 1);
			if (!pool.IsPresent(numbered))
				break;
			addDescription(numbered);
		}
	}
}

TPCString AMissionController::FindObjectiveName(int objective)
{
	TCString name;
	name.Format("%s%d", jpog::MissionProgress::GetTextName(*this, "_O").GetString(0), objective + 1);
	return TSystem::GetCStringPool()->Get(name);
}

TPCString AMissionController::FindObjectiveTip(int objective)
{
	const TCString prefix = jpog::MissionProgress::GetTextName(*this, "_OT");
	Toshi::TCStringPool& pool = *TSystem::GetCStringPool();
	TCString name;
	name.Format("%s%d_1", prefix.GetString(0), objective + 1);
	if (!pool.IsPresent(name))
		name.Format("%s%d", prefix.GetString(0), objective + 1);
	return pool.Get(name);
}

void AMissionController::SetObjectiveParameters(int objective, int count, PPropertyValue* values)
{
	if (objective >= m_iObjectiveCount)
		return; // Quirk `mission-third-objective`
	AObjectiveInfo& info = m_pObjectives[objective];
	info.m_bHasValues = true;
	info.m_iValues = count;
	for (int i = 0; i < count && i < AObjectiveInfo::VALUE_COUNT; ++i)
		info.m_aoValues[i] = values[i];
}

void AMissionController::RefreshObjectiveStrings(AObjectiveInfo& objective)
{
	if (!objective.m_bHasValues)
		return;
	Toshi::TLocale& locale = *TSystem::GetLocale();
	const auto format = [&](const TPCString& name)
	{ return ALocale::FormatTags(locale.Get(name), objective.m_iValues, objective.m_aoValues); };
	objective.m_oName = format(objective.m_sName);
	for (int i = 0; i < objective.m_iDescriptions; ++i)
		objective.m_aoDescriptions[i] = format(objective.m_asDescriptions[i]);
	objective.m_oTip = format(objective.m_sTip);
}

TLString AMissionController::GetObjectiveName(int objective)
{
	RefreshObjectiveStrings(m_pObjectives[objective]);
	return m_pObjectives[objective].m_oName;
}

TLString AMissionController::GetObjectiveTip(int objective)
{
	RefreshObjectiveStrings(m_pObjectives[objective]);
	return m_pObjectives[objective].m_oTip;
}

TLString AMissionController::GetObjectiveDescription(int objective, int index)
{
	RefreshObjectiveStrings(m_pObjectives[objective]);
	return m_pObjectives[objective].m_aoDescriptions[index];
}

bool AMissionController::IsFossilGroundUnlocked(const TPCString& ground)
{
	return m_oUnlockedGrounds.FindFirst(ground) != -1;
}

void AMissionController::UnlockFossilGround(const TPCString& ground)
{
	m_oUnlockedGrounds.Insert(ground, true);
}

void AMissionController::ClearFossilGrounds()
{
	m_oUnlockedGrounds.Clear();
}

AMissionFnMap* AMissionController::RegisterMissionActionFn(const char* name, const AMissionFnPtrWrapper& function)
{
	if (AMissionFnMap* known = GetFunctionMap(name))
		return known;
	auto* map = new AMissionFnMap;
	map->m_sName = name;
	map->m_oFunction = function;
	m_oFunctions.InsertTail(map);
	return map;
}

AMissionFnMap* AMissionController::GetFunctionMap(const char* name)
{
	for (AMissionFnMap* map = m_oFunctions.Begin(); map != m_oFunctions.End(); map = map->Next())
	{
		if (map->m_sName.CompareNoCase(name, -1) == 0)
			return map;
	}
	return nullptr;
}

AMissionFSM* AMissionController::GetFSM(const char* name)
{
	for (AMissionFSM* machine = m_oMachines.Begin(); machine != m_oMachines.End(); machine = machine->Next())
	{
		if (machine->m_sName.CompareNoCase(name, -1) == 0)
			return machine;
	}
	return nullptr;
}

AMissionFSM* AMissionController::GetMissionFSM(int mission)
{
	const TCString path = TCString(MISSION_DIRECTORY) + m_pMissions[mission].m_sFile;
	for (AMissionFSM* machine = m_oMachines.Begin(); machine != m_oMachines.End(); machine = machine->Next())
	{
		if (machine->m_sPath.CompareNoCase(path.GetString(0), -1) == 0)
			return machine;
	}
	return nullptr;
}

bool AMissionController::LoadMission(const TCString& path)
{
	if (GetFSM(path.GetString(0)))
		return true;
	const auto parser = std::make_unique<AMissionParser>(); // the original has it on the stack
	auto machine = std::make_unique<AMissionFSM>();
	if (!parser->LoadMissionFile(this, path, machine.get()))
		return false;
	m_oMachines.InsertTail(machine.release());
	return true;
}

bool AMissionController::RegisterInternalFunctions()
{
	RegisterMissionActionFn("SysInternalInfoFn", &AMission::SysInternalInfoFn);
	RegisterMissionActionFn("SysInternalSystemActiveFn", &AMission::SysInternalSystemActiveFn);
	RegisterMissionActionFn("SysInternalGetParamVarFn", &AMission::SysInternalGetParamVarFn);
	RegisterMissionActionFn("SysInternalGetParamOneFn", &AMission::SysInternalGetParamOneFn);
	RegisterMissionActionFn("SysInternalFeatureDisableFn", &AMission::SysInternalFeatureDisableFn);
	RegisterMissionActionFn("SysInternalFeatureEnableFn", &AMission::SysInternalFeatureEnableFn);
	RegisterMissionActionFn("SysInternalFossilsEnableFn", &AMission::SysInternalFossilsEnableFn);
	RegisterMissionActionFn("SysInternalResearchDisableFn", &AMission::SysInternalResearchDisableFn);
	RegisterMissionActionFn("SysInternalMailDisableFn", &AMission::SysInternalMailDisableFn);
	RegisterMissionActionFn("SysInternalObjParamFn", &AMission::SysInternalObjParamFn);
	RegisterMissionActionFn("SysInternalMisParamFn", &AMission::SysInternalMisParamFn);
	return true;
}
