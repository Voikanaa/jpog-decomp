#include "game/ADefaultState.h"

#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AGUISystem.h"
#include "game/AMoviePlayer.h"
#include "game/AMusicManager.h"
#include "game/AParkManager.h"
#include "game/AStartMenuState.h"
#include "game/ATacMapState.h"
#include "game/ATarget.h"
#include "game/AUnit.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitInfoState.h"
#include "game/AUnitSelection.h"
#include "game/AUnitSelectionHudElement.h"
#include "game/ParkState.h"
#include "game/StateLink.h"
#include "game/UnitLink.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TGUIWidget;
using Toshi::TInputInterface;
using Toshi::TLString;
using Toshi::TObject;
using Commands = AGUICommands;

JPOG_DEFINE_CLASS(ADefaultState, AScrollingState)

bool ADefaultState::sm_bChangeCameraOnActivate = true;

namespace
{

// Our names. The second one is for when nothing is selected and the pointer is not at a unit.
constexpr auto HUD_WITH_UNIT = static_cast<AGUIGameHUD::HUDComponents>(0x59F4B);
constexpr auto HUD_WITHOUT_UNIT = static_cast<AGUIGameHUD::HUDComponents>(0x5B24B);
constexpr auto NO_MARKS = static_cast<AUnitSelection::UnitSelectionType>(0);

// Walls are buildings, but without a dialog.
bool HasDialog(const AUnit& unit)
{
	return unit.IsA(AUnitBuilding::m_sClass) && !unit.IsWall();
}

} // namespace

ADefaultState::ADefaultState()
{
	if (Toshi::AMoviePlayer* player = jpog::GetMoviePlayer())
	{
		player->StopMovie();
		player->ShutdownMoviePlayer();
	}
}

ADefaultState::~ADefaultState() = default;

bool ADefaultState::ProcessInput(const TInputInterface::InputEvent* event, AInputMap* map)
{
	if (IsExactly(m_sClass) && jpog::ProcessCheatCodeInput(event, map))
		return true;
	return AScrollingState::ProcessInput(event, map);
}

bool ADefaultState::ProcessCommand(Commands::eSimJPCommandEnum command, TGUIWidget* widget)
{
	AGUISystem* gui = AGUISystem::GetGUISystem();
	AUnitSelection& selection = *AParkManager::GetUnitSelection();
	const auto deselect = [&]
	{
		selection.SetSelectedUnit(nullptr);
		UpdateSelectedUnit();
		ACameraManager::GetCameraManager()->SetCameraType(m_pWorldCamera);
	};
	m_bHUDVisibleAfter = true;
	switch (command)
	{
	case Commands::COMMAND_TOGGLE_HUD:
		gui->SetHUDVisible(!gui->IsHUDVisible());
		gui->UpdateHUDComponents();
		return true;
	case Commands::COMMAND_SELECT:
	{
		// Only in the park, not at the widgets over it.
		Toshi::TGUIScreen* screen = jpog::GetGUIScreen();
		if (screen->GetWidgetUnderPointer() != screen)
			break;
		AUnit* unit = m_pTargeted ? m_pTargeted->GetUnit() : nullptr;
		if (unit == nullptr)
		{
			if (selection.GetSelectedUnit() != nullptr)
				deselect();
			break;
		}
		if (HasDialog(*unit))
		{
			TransferControl(new AUnitInfoState(m_pTargeted));
			return true;
		}
		selection.SetSelectedUnit(unit);
		unit->GetTypeInfo()->SetSelectedFlag();
		UpdateSelectedUnit();
		ACameraManager::GetCameraManager()->SetCameraType(m_pFollowCamera);
		return true;
	}
	case Commands::COMMAND_NEXT_SELECTION:
		selection.SelectNextUnitSameType();
		selection.GetSelectedUnit(m_pSelected);
		UpdateSelectedUnit();
		return true;
	case Commands::COMMAND_PREV_SELECTION:
		selection.SelectPrevUnitSameType();
		selection.GetSelectedUnit(m_pSelected);
		UpdateSelectedUnit();
		return true;
	case Commands::COMMAND_TAC_MAP_ACTIVATE:
		TransferControl(new ATacMapState);
		return true;
	case Commands::COMMAND_CANCEL:
	case Commands::COMMAND_BACK:
	case Commands::COMMAND_CLOSE:
	case Commands::COMMAND_CONTEXT1:
		gui->SetHUDVisible(true);
		if (selection.GetSelectedUnit() != nullptr)
			deselect();
		else
			TransferControl(new AStartMenuState);
		return true;
	default:
		break;
	}
	return AGameState::ProcessCommand(command, widget);
}

bool ADefaultState::OnUpdate(float deltaTime)
{
	const float time = m_fUpdateTime - deltaTime;
	if (time < 0.0f)
	{
		m_fUpdateTime = m_fUpdateInterval;
		jpog::GetTarget()->GetTargettedUnit(nullptr, nullptr, nullptr); // not used
		UpdateSelectedUnit();
	}
	else
		m_fUpdateTime = time;
	return AScrollingState::OnUpdate(deltaTime);
}

void ADefaultState::OnInsertion()
{
	AGameState::OnInsertion();
	GetHUDState().SetHUD(HUD_WITH_UNIT);
	m_pFollowCamera = TClass::Find("AFollowCamera", nullptr);
	m_pWorldCamera = TClass::Find("AWorldCamera", nullptr);
	GetHUDState().SetContextCommands(Commands::COMMAND_NONE, Commands::COMMAND_NONE, Commands::COMMAND_NONE,
	                                 Commands::COMMAND_PARK_MANAGER);
	AMusicManager::GetInstance()->StartAmbientLoop();
}

void ADefaultState::OnRemoval()
{
	m_pTargeted = nullptr;
	m_pSelected = nullptr;
	AGameState::OnRemoval();
}

void ADefaultState::OnActivate()
{
	AScrollingState::OnActivate();
	jpog::ResetCheatCodeInput();
	AGUISystem* gui = AGUISystem::GetGUISystem();
	m_fUpdateTime = 0.0f;
	AParkEventSystem& events = *AParkEventSystem::GetParkEventSystem();
	m_oEventAdded.Connect(&events.GetEventAddedEmitter(), this, OnParkEvent, 0);
	m_oEventRemoved.Connect(&events.GetEventRemovedEmitter(), this, OnParkEvent, 0);
	gui->SetHUDVisible(jpog::IsNewPark() && m_bHUDVisible);

	AUnitSelection& selection = *AParkManager::GetUnitSelection();
	if (sm_bChangeCameraOnActivate)
	{
		ACameraManager& cameras = *ACameraManager::GetCameraManager();
		selection.GetSelectedUnit(m_pSelected);
		UpdateSelectedUnit();
		cameras.SetCameraType(m_pSelected ? m_pFollowCamera : m_pWorldCamera);
		cameras.GetActiveCamera()->SetProjectionCentre(0.5f, 0.5f, true);
	}
	selection.SetSelectionType(NO_MARKS);
	selection.SetSelectionColour(AUnitSelection::COLOUR_BLUE);
	AParkManager& park = *AParkManager::GetParkManager();
	if (park.IsNewGame())
		park.SetIsNewGame(false);
}

void ADefaultState::OnDeactivate()
{
	AGUISystem* gui = AGUISystem::GetGUISystem();
	m_oEventAdded.Disconnect();
	m_oEventRemoved.Disconnect();
	m_bHUDVisible = gui->IsHUDVisible();
	gui->SetHUDVisible(m_bHUDVisibleAfter);
	AScrollingState::OnDeactivate();
}

void ADefaultState::FlushUnitProxy()
{
	m_pTargeted = nullptr;
	m_pSelected = nullptr;
}

void ADefaultState::UpdateSelectedUnit()
{
	GetHUDState().SetContextCommand(
	    AGUIGameHUD::CONTEXT_BUTTON_2,
	    AParkEventSystem::GetParkEventSystem()->IsFolderSetEmpty() ? Commands::COMMAND_NONE : Commands::COMMAND_MAIL);
	AUnitSelection& selection = *AParkManager::GetUnitSelection();
	AUnit* target = jpog::GetTarget()->GetTargettedUnit(nullptr, nullptr, nullptr);
	AUnit* selected = selection.GetSelectedUnit();
	if (selected != nullptr && (HasDialog(*selected) || selected->IsDying()))
	{
		selection.SetSelectedUnit(nullptr);
		selected = nullptr;
		m_pSelected = nullptr;
	}

	AHudElement* element = AGUISystem::GetGUISystem()->FindHudElement(&AUnitSelectionHudElement::m_sClass);
	auto& boxes = static_cast<AUnitSelectionHudElement&>(*element);
	boxes.ResetSelection();
	AGUIGameHUD::HUDComponents components = HUD_WITHOUT_UNIT;
	if (target != nullptr && target->IsSelectable())
	{
		m_pTargeted = jpog::GetUnitProxy(*target);
		boxes.AddBoxSelectionUnit(m_pTargeted, AUnitSelection::GetSelectionColour(AUnitSelection::COLOUR_BLUE), "");
		selection.SetTargetedUnit(target);
		selection.SetTargetColour(AUnitSelection::COLOUR_BLUE);
		components = HUD_WITH_UNIT;
	}
	else if (m_pTargeted)
	{
		m_pTargeted = nullptr;
		selection.SetTargetedUnit(nullptr);
	}

	if (selected != nullptr)
	{
		m_pSelected = jpog::GetUnitProxy(*selected);
		boxes.AddBoxSelectionUnit(m_pSelected, AUnitSelection::GetSelectionColour(AUnitSelection::COLOUR_YELLOW), "");
		ACameraManager::GetCameraManager()->SetCameraType(m_pFollowCamera);
		components = HUD_WITH_UNIT;
	}
	else if (m_pSelected)
	{
		ACameraManager::GetCameraManager()->SetCameraType(m_pWorldCamera);
		GetHUDState().SetStatusMessage(TLString());
		GetHUDState().SetHintMessage(TLString(), 0.00001f); // gone at once, as 0 would be for ever
		m_pSelected = nullptr;
	}
	GetHUDState().SetHUD(components);
}

bool ADefaultState::OnParkEvent(ADefaultState* state, AParkEventSystem*, AParkEvent*)
{
	state->UpdateSelectedUnit();
	return true;
}

bool ADefaultState::GetChangeCameraOnActivate()
{
	return sm_bChangeCameraOnActivate;
}
