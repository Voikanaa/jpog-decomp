#include "game/ATriggerPlaceState.h"

#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AMusterTrigger.h"
#include "game/AParkManager.h"
#include "game/ATarget.h"
#include "game/ATriggerManager.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_CLASS(ATriggerPlaceState, AScrollingState)

namespace
{

constexpr int BUTTON_A = 0x1000D;
constexpr int BUTTON_X = 0x1000F;
constexpr int POINT_TARGET = 4;
constexpr unsigned int MATERIAL_POINT = 5;
constexpr float HALF_DECAL = 2.0f;

AAreaTrigger* GetTrigger(ATriggerManager& triggers, int index)
{
	return static_cast<AAreaTrigger*>(triggers.GetTriggerFromIndex(index));
}

float SnapToGrid(float value)
{
	// Quirk `trigger-negative`: as the original does, which puts negative places far away at the other side.
	const auto whole = static_cast<unsigned int>(static_cast<int>(value));
	return static_cast<float>(whole - whole % ASimJPTerrain::s_uiTerrainUIBlockSize);
}

} // namespace

ATriggerPlaceState::ATriggerPlaceState() = default;

ATriggerPlaceState::~ATriggerPlaceState() = default;

bool ATriggerPlaceState::ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map)
{
	const Toshi::TInputInterface::EventType type = event->GetEventType();
	const int doodad = event->GetDoodad();
	if (m_ePlaceState != STATE_VIEW || (doodad != BUTTON_A && doodad != BUTTON_X) ||
	    (type != Toshi::TInputInterface::EVENT_BUTTON_DOWN && type != Toshi::TInputInterface::EVENT_BUTTON_REPEAT))
		return AScrollingState::ProcessInput(event, map);

	m_pViewedTrigger = doodad == BUTTON_X ? GetNextTrigger() : GetPrevTrigger();
	SetHUDMessage(m_ePlaceState, m_iViewedTrigger);
	if (m_pViewedTrigger) // the original needs one
		ACameraManager::GetCameraManager()->GetActiveCamera()->SetFocalPoint(
		    m_pViewedTrigger->GetTriggerPosition(0).GetVector3XZ(), true);
	return true;
}

bool ATriggerPlaceState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	const bool isDone = m_ePlaceState == STATE_VIEW ? ProcessCommand_Viewing(command) : ProcessCommand_Placing(command);
	return isDone || AGameState::ProcessCommand(command, widget);
}

// The camera stays, as the original doesn't call AScrollingState.
bool ATriggerPlaceState::OnUpdate(float)
{
	TVector3 position = jpog::GetTarget()->GetTargettedTerrain();
	if (m_bSnaps)
	{
		position.x = SnapToGrid(position.x);
		position.z = SnapToGrid(position.z);
	}
	TVector2 cursor;
	cursor.SetXZFromVector3(position);
	AParkManager::GetTerrain()->ClampPositionToTerrain(cursor);
	if (!cursor.IsEqual(m_vCursor))
	{
		m_vCursor = cursor;
		DestroyDecal(POINT_TARGET);
		PlaceDecal(position, POINT_TARGET);
	}
	if (m_ePlaceState == STATE_PLACE && m_iNumPoints > CORNERS)
	{
		m_pNewTrigger->SetTriggerArea(m_avPoints, CORNERS);
		m_pNewTrigger->SetTargetPos(m_avPoints[POINT_TARGET]);
		SetState_View();
		m_bHasChanged = true;
	}
	return true;
}

void ATriggerPlaceState::OnActivate()
{
	AParkManager::GetParkManager()->Pause(true);
	m_pTriggers = AParkManager::GetTriggerManager();
	AScrollingState::OnActivate();
	SetState_View();
	SetHUDMessage(m_ePlaceState, m_iViewedTrigger);
}

// The original doesn't call AScrollingState here either.
void ATriggerPlaceState::OnDeactivate()
{
	AParkManager::GetParkManager()->Pause(false);
	if (m_iNewTrigger != -1)
		m_pTriggers->DeleteTrigger(m_iNewTrigger);
	for (int i = 0; i < POINTS; ++i)
		DestroyDecal(i);
}

// Viewing

bool ATriggerPlaceState::ProcessCommand_Viewing(AGUICommands::eSimJPCommandEnum command)
{
	switch (command)
	{
	case AGUICommands::COMMAND_PLACE:
		SetState_Place();
		m_bHasChanged = true;
		return true;
	case AGUICommands::COMMAND_TOGGLE_VISIBLE:
		if (m_pViewedTrigger)
			m_pViewedTrigger->SetVisible(!m_pViewedTrigger->IsVisible());
		return true;
	case AGUICommands::COMMAND_DELETE:
		if (m_iViewedTrigger != -1)
		{
			m_pTriggers->DeleteTrigger(m_iViewedTrigger);
			--m_iViewedTrigger;
			m_pViewedTrigger = GetTrigger(*m_pTriggers, m_iViewedTrigger);
			if (!m_pViewedTrigger)
				m_iViewedTrigger = -1;
			m_bHasChanged = true;
		}
		return true;
	default:
		return false;
	}
}

AAreaTrigger* ATriggerPlaceState::GetNextTrigger()
{
	if (m_iViewedTrigger == -1)
		return nullptr;
	int index = m_iViewedTrigger + 1;
	if (index >= m_pTriggers->GetTriggerCount())
		index = 0;
	AAreaTrigger* trigger = GetTrigger(*m_pTriggers, index);
	if (!trigger)
		return m_pViewedTrigger;
	m_iViewedTrigger = index;
	m_bHasChanged = true;
	return trigger;
}

AAreaTrigger* ATriggerPlaceState::GetPrevTrigger()
{
	if (m_iViewedTrigger == -1)
		return nullptr;
	int index = m_iViewedTrigger - 1;
	if (index < 0)
		index = m_pTriggers->GetTriggerCount() - 1;
	AAreaTrigger* trigger = GetTrigger(*m_pTriggers, index);
	if (!trigger)
		return m_pViewedTrigger;
	m_iViewedTrigger = index;
	m_bHasChanged = true;
	return trigger;
}

// Quirk `trigger-corners`: a new trigger that already has three corners is kept, although it has no area then.
void ATriggerPlaceState::SetState_View()
{
	m_ePlaceState = STATE_VIEW;
	if (m_iNewTrigger == -1)
	{
		m_pViewedTrigger = GetTrigger(*m_pTriggers, 0);
		m_iViewedTrigger = m_pViewedTrigger ? 0 : -1;
	}
	else if (m_iNumPoints < 3)
	{
		m_pTriggers->DeleteTrigger(m_iNewTrigger);
		m_pViewedTrigger = GetTrigger(*m_pTriggers, m_iViewedTrigger);
		if (!m_pViewedTrigger)
			m_iViewedTrigger = -1;
	}
	else
	{
		m_pViewedTrigger = m_pNewTrigger;
		m_iViewedTrigger = m_iNewTrigger;
	}
	m_pNewTrigger = nullptr;
	m_iNewTrigger = -1;
	m_bHasChanged = true;
	GetHUDState().SetContextCommands(
	    AGUICommands::COMMAND_BACK, AGUICommands::COMMAND_DELETE, AGUICommands::COMMAND_PLACE,
	    m_pViewedTrigger ? AGUICommands::COMMAND_TOGGLE_VISIBLE : AGUICommands::COMMAND_NONE);
	SetHUDMessage(m_ePlaceState, m_iViewedTrigger);
}

// Placing

bool ATriggerPlaceState::ProcessCommand_Placing(AGUICommands::eSimJPCommandEnum command)
{
	switch (command)
	{
	case AGUICommands::COMMAND_PLACE:
		if (m_iNumPoints < POINTS) // the original trusts OnUpdate to come first
			m_avPoints[m_iNumPoints++] = m_vCursor;
		break;
	case AGUICommands::COMMAND_DELETE:
		if (m_iNumPoints > 1)
			--m_iNumPoints;
		break;
	case AGUICommands::COMMAND_BACK:
		SetState_View();
		break;
	default:
		return false;
	}
	m_bHasChanged = true;
	return true;
}

void ATriggerPlaceState::SetState_Place()
{
	m_ePlaceState = STATE_PLACE;
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_BACK, AGUICommands::COMMAND_DELETE,
	                                 AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_PLACE);
	m_iNumPoints = 0;
	m_iNewTrigger = m_pTriggers->AddTrigger(new AMusterTrigger());
	m_pNewTrigger = GetTrigger(*m_pTriggers, m_iNewTrigger);
	m_bHasChanged = true;
	SetHUDMessage(m_ePlaceState, m_iNewTrigger);
}

// The marks on the ground

void ATriggerPlaceState::Render()
{
	if (!m_bHasChanged)
		return;
	if (m_ePlaceState == STATE_VIEW)
		RenderViewedTrigger();
	else
		RenderPlacingTrigger();
	m_bHasChanged = false;
}

void ATriggerPlaceState::RenderViewedTrigger()
{
	if (m_iViewedTrigger == -1)
		return;
	for (int i = 0; i < POINTS; ++i)
	{
		TVector3 position = i == POINT_TARGET ? m_pViewedTrigger->GetTargetPos().GetVector3XZ()
		                                      : m_pViewedTrigger->GetTriggerPosition(i).GetVector3XZ();
		AParkManager::GetTerrain()->ClampPositionToTerrain(position);
		DestroyDecal(i);
		PlaceDecal(position, i);
	}
}

void ATriggerPlaceState::RenderPlacingTrigger()
{
	if (m_iNewTrigger == -1)
		return;
	for (int i = 0; i < m_iNumPoints; ++i)
	{
		TVector3 position = m_avPoints[i].GetVector3XZ();
		AParkManager::GetTerrain()->ClampPositionToTerrain(position);
		DestroyDecal(i);
		PlaceDecal(position, i);
	}
}

void ATriggerPlaceState::PlaceDecal(const TVector3& position, const int& point)
{
	const float left = position.x - HALF_DECAL;
	const float right = position.x + HALF_DECAL;
	const float front = position.z - HALF_DECAL;
	const float back = position.z + HALF_DECAL;
	TVector2 corners[4] = {TVector2(left, front), TVector2(right, front), TVector2(right, back), TVector2(left, back)};
	TVector2 uvs[4] = {TVector2(0.0f, 0.0f), TVector2(1.0f, 0.0f), TVector2(1.0f, 1.0f), TVector2(0.0f, 1.0f)};
	const TVector3 colour = point == POINT_TARGET ? TVector3(0.0f, 0.0f, 1.0f) : TVector3(1.0f, 1.0f, 0.0f);
	m_apDecals[point] = jpog::CreateDecal(corners, uvs, jpog::GetGameMaterial(MATERIAL_POINT), colour, 4, 1.0f);
}

// The original keeps the pointer, and would free the decal twice if the state became active again.
void ATriggerPlaceState::DestroyDecal(const int& point)
{
	jpog::DestroyDecal(m_apDecals[point]);
	m_apDecals[point] = nullptr;
}

void ATriggerPlaceState::SetHUDMessage(PlaceState state, int trigger)
{
	Toshi::TCString text;
	text.Format(state == STATE_VIEW ? "MODE: View - TRIGGER: %i" : "MODE: Create - TRIGGER: %i", trigger);
	GetHUDState().SetStatusMessage(Toshi::TSystem::GetLocale()->GetTemporary(Toshi::TWString(text)));
}
