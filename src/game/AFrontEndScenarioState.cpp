#include "game/AFrontEndScenarioState.h"

#include "game/AGUIInputContext.h"
#include "game/AGUISystem.h"
#include "game/AMissionController.h"
#include "game/AMoviePlayer.h"
#include "game/AMusicManager.h"
#include "game/ASoundManager.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "pguicore/PGUIButton.h"
#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUIItemChangeEvent.h"
#include "pguicore/PGUIItemData.h"
#include "pguicore/PGUIListBox.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/file/TFile.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TGUIWidget;
using Toshi::TObject;
using Toshi::TSystem;

JPOG_DEFINE_CLASS(AFrontEndScenarioState, AFrontEndDialogState)

namespace
{

constexpr int SOUND_ERROR = 0xB;
constexpr int START_DOODAD = 0x1000B; // a button of the gamepad
constexpr float MUSIC_FADE = 1000.0f;
constexpr const char* DEFAULT_PREVIEW = "Data/Matlibs/bkg_ParkEmgy.tml";

AMissionController& GetMissions()
{
	return *AMissionController::GetInstance();
}

void SetText(TGUIWidget* widget, const char* text)
{
	widget->SetParameter(0, TSystem::GetLocale()->Get(text));
}

} // namespace

bool AFrontEndScenarioState::s_bMissionMode = false;

AFrontEndScenarioState::AFrontEndScenarioState() : AFrontEndDialogState("FrontEndScenario")
{
}

// Quirk `scenario-destructor`: the original crashes here if the state never was in the stack.
AFrontEndScenarioState::~AFrontEndScenarioState()
{
	if (m_pList == nullptr)
		return;
	m_pList->DeleteItemList();
	m_pList->RemoveAllItems();
}

void AFrontEndScenarioState::SetMissionMode(bool isMissionMode)
{
	s_bMissionMode = isMissionMode;
}

// -1 if there is none. Quirk `scenario-empty-list`: the original crashes if the list has no selection, which is only
// possible when it is empty: it selects its first item when it gets the focus.
int AFrontEndScenarioState::GetSelectedMission() const
{
	PGUIItemData* item = m_pList->GetSelectedItem();
	return item != nullptr ? GetMissions().FindMissionForName(item->GetParameterValues()[0].GetTLString()) : -1;
}

void AFrontEndScenarioState::StartOrBeep()
{
	const int mission = GetSelectedMission();
	if (GetMissions().IsMissionEnabled(mission) && GetMissions().IsMissionOpen(mission))
		Start();
	else
		ASoundManager::GetInstance()->PlaySound(SOUND_ERROR);
}

bool AFrontEndScenarioState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, TGUIWidget* widget)
{
	if (command != AGUICommands::COMMAND_START)
		return ARootState::ProcessCommand(command, widget);
	StartOrBeep();
	return true;
}

bool AFrontEndScenarioState::OnUpdate(float deltaTime)
{
	return AFrontEndDialogState::OnUpdate(deltaTime);
}

int AFrontEndScenarioState::FillList()
{
	m_pList->RemoveAllItems();
	m_pList->RefreshItemList();
	const int count = GetMissions().GetNumMissions();
	int shown = 1;
	PGUIItemData* firstItem = nullptr;
	PGUIItemData* firstIncomplete = nullptr;
	for (int i = 1; i < count; ++i)
	{
		// The exercises come before the missions.
		const bool isAction = GetMissions().IsMissionAction(i);
		if (isAction && !s_bMissionMode)
			break;
		if (!isAction && s_bMissionMode)
			continue;
		if (s_bMissionMode && m_iFirstMission < 0)
		{
			m_iFirstMission = i;
			shown = i;
		}
		if (!GetMissions().IsMissionEnabled(i))
			continue;
		const unsigned int enabled = GetMissions().IsMissionOpen(i) ? TGUIWidget::STATE_ENABLED : 0u;
		auto* item = new PGUIItemData(1, TGUIWidget::STATE_VISIBLE | enabled);
		item->GetParameterValues()[0] = PPropertyValue(GetMissions().GetMissionName(i));
		m_pList->AddItem(item);
		// Quirk `scenario-no-first`: only the list of the missions has a first item. When all exercises are complete,
		// the list box itself selects one later, with the focus.
		if (firstItem == nullptr && shown == m_iFirstMission)
		{
			firstItem = item;
			shown = i;
		}
		if (firstIncomplete == nullptr && !GetMissions().IsMissionComplete(i))
		{
			firstIncomplete = item;
			shown = i;
		}
	}
	m_pList->RefreshItemList();
	if (PGUIItemData* selected = firstIncomplete != nullptr ? firstIncomplete : firstItem)
	{
		m_pList->SelectItem(selected);
		m_pList->RefreshItemList();
	}
	return shown;
}

void AFrontEndScenarioState::ShowCompleted(int mission)
{
	const bool isComplete = GetMissions().IsMissionComplete(mission);
	m_pCompleted->SetState(TGUIWidget::STATE_VISIBLE, isComplete);
	m_pCompleted->SetState(TGUIWidget::STATE_SELECTED, isComplete);
}

void AFrontEndScenarioState::ShowKind(int mission)
{
	if (!s_bMissionMode)
		SetText(m_pKind, GetMissions().IsMissionTutorial(mission) ? "Mission_Tutorial" : "Mission_Advanced");
	else if (GetMissions().IsMissionAttack(mission))
		SetText(m_pKind, "Mission_Attack");
	else if (GetMissions().IsMissionMuster(mission))
		SetText(m_pKind, "Mission_Muster");
	else if (GetMissions().IsMissionSafari(mission))
		SetText(m_pKind, "Mission_Safari");
}

void AFrontEndScenarioState::ShowInfo(int mission)
{
	if (GetMissions().IsMissionOpen(mission))
		m_pInfo->SetParameter(0, GetMissions().GetMissionDescription(mission));
	else
		SetText(m_pInfo, s_bMissionMode ? "Mission_Disabled" : "Mission_Exercise_Disabled");
}

void AFrontEndScenarioState::OnInsertion()
{
	AFrontEndDialogState::OnInsertion();
	const Toshi::TGUIScreen* screen = AGUISystem::GetGUISystem()->GetScreen();
	m_pDialog->SetPosition(0, 0);
	m_pDialog->SetFixedSize(screen->GetWidth(), screen->GetHeight());
	m_pDialog->Layout(-1, -1);
	m_pDialog->Pack();
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_BACK, AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE,
	                                 AGUICommands::COMMAND_NONE);
	GetHUDState().ClearBackgroundPicture();

	m_pList = static_cast<PGUIListBox*>(m_pDialog->FindNamedChild("ScenarioList"));
	const int mission = FillList();
	m_pCompleted = m_pDialog->FindNamedChild("Completed");
	ShowCompleted(mission);
	UpdatePreview(mission);
	m_pInfo = m_pDialog->FindNamedChild("ScenarioInfo");
	m_pKind = m_pDialog->FindNamedChild("Tutorial");
	if (m_pInfo != nullptr)
	{
		// Quirk `scenario-rescue-label`: where it means the rescue missions, the original asks for safaris again, so
		// the label of a rescue mission that is selected at first stays as it was.
		ShowKind(mission);
		ShowInfo(mission);
	}

	AGUIInputContext::AddWidgetAction(m_pList, START_DOODAD, AGUICommands::COMMAND_START);
	m_oRowListener.Connect(m_pList->GetItemChangeEmitter(), this, OnRowChange, 0);
	auto* start = static_cast<PGUIButton*>(m_pDialog->FindNamedChild("Start"));
	m_oStartListener.Connect(start->GetActionEmitter(), this, OnStartEvent, 0);
	if (TGUIWidget* heading = m_pDialog->FindNamedChild("Heading"))
		SetText(heading, s_bMissionMode ? "Mission_SelectMission" : "Mission_Exercise");
}

void AFrontEndScenarioState::OnRemoval()
{
	AFrontEndDialogState::OnRemoval();
}

void AFrontEndScenarioState::OnActivate()
{
	if (Toshi::AMoviePlayer* player = jpog::GetMoviePlayer())
	{
		player->RenderMovie(false);
		player->StopMovie();
	}
	AFrontEndDialogState::OnActivate();
}

void AFrontEndScenarioState::OnDeactivate()
{
	AFrontEndDialogState::OnDeactivate();
}

void AFrontEndScenarioState::Render()
{
}

bool TSTDCALL AFrontEndScenarioState::OnRowChange(AFrontEndScenarioState* state, PGUIListBox*,
                                                  Toshi::PGUIItemChangeEvent*)
{
	const int mission = state->GetSelectedMission();
	if (mission < 0 || mission >= GetMissions().GetNumMissions())
		return true;
	state->ShowCompleted(mission);
	state->ShowKind(mission);
	if (s_bMissionMode && !GetMissions().IsMissionAttack(mission) && !GetMissions().IsMissionMuster(mission) &&
	    !GetMissions().IsMissionSafari(mission) && GetMissions().IsMissionRescue(mission))
		SetText(state->m_pKind, "Mission_Rescue");
	if (state->m_pInfo != nullptr)
	{
		state->ShowInfo(mission);
		state->UpdatePreview(mission);
	}
	return true;
}

bool TSTDCALL AFrontEndScenarioState::OnStartEvent(AFrontEndScenarioState* state, PGUIButton*, Toshi::TGUIActionEvent*)
{
	state->StartOrBeep();
	return true;
}

void AFrontEndScenarioState::Start()
{
	const int mission = GetSelectedMission();
	if (mission < 0 || mission >= GetMissions().GetNumMissions())
		return;
	ASoundManager::GetInstance()->StopAllSounds();
	AMusicManager::GetInstance()->StopAllMusic(MUSIC_FADE);
	jpog::ResetForNewGame();
	jpog::SetNewPark(false);
	GetMissions().SetCurrentMission(mission);
	TransferControl(jpog::CreateDefaultState());
}

void AFrontEndScenarioState::UpdatePreview(int mission)
{
	const TCString name = GetMissions().GetMissionPreviewName(mission);
	TCString path("local:");
	path.Concat(name, -1);
	const char* preview = DEFAULT_PREVIEW;
	if (Toshi::TFile* file = Toshi::TFile::Create(path, 1))
	{
		Toshi::TFile::Destroy(file);
		preview = name.GetString(0);
	}
	GetHUDState().ClearBackgroundPicture();
	GetHUDState().SetBackgroundMatLib(preview);
}
