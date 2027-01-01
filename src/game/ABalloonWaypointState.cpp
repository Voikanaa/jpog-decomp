#include "game/ABalloonWaypointState.h"

#include "game/AAnimatableObject.h"
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AConstants.h"
#include "game/ALocale.h"
#include "game/AModelRepos.h"
#include "game/AParkManager.h"
#include "game/ARootStateController.h"
#include "game/ASoundManager.h"
#include "game/ASteer.h"
#include "game/ATacMapState.h"
#include "game/ATarget.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitManager.h"
#include "game/AUnitStaff.h"
#include "game/AVisBalloonComponent.h"
#include "game/GameKernel.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "ppropertyparser/PPropertyValue.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TKernelInterface.h"
#include "toshi/kernel/TScheduler.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"
#include "toshi/render/TGFXFileObject.h"
#include "toshi/render/TSceneObject.h"
#include "toshi/terrain/THeightField.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector3;

JPOG_DEFINE_NO_STATICS(ABalloonWaypointState)
JPOG_DEFINE_CLASS_COMMON(ABalloonWaypointState, AScrollingState)

const Toshi::TCString ABalloonWaypointState::m_scoWaypointUnitName("waypoint");
const float ABalloonWaypointState::m_scfMinDistBetweenWaypoints = 1.0f;
const float ABalloonWaypointState::m_scfHeightInc = 0.5f;
const float ABalloonWaypointState::m_scfMaxHeight = 16.0f;
const float ABalloonWaypointState::m_scfMinHeight = 16.0f;
const float ABalloonWaypointState::m_scfSkyHeight = 40.0f;
const float ABalloonWaypointState::m_scfSeaHeight = 10.0f;
const float ABalloonWaypointState::m_scfMaxSpeed = 100.0f;

namespace
{

using Waypoint = Toshi::TNodeWrapper<AUnit>;

constexpr auto HUD_COMPONENTS = static_cast<AGUIGameHUD::HUDComponents>(0x5704B);

enum Sound : int
{
	SOUND_DELETED = 5,
	SOUND_PLACED = 9
};

enum Text : int
{
	TEXT_TOO_FAR = 0x146C,
	TEXT_TOO_MANY = 0x146E,
	TEXT_TOO_CLOSE = 0x146F,
	TEXT_LENGTH = 0x1470
};

void ShowHint(const Toshi::TLString& text)
{
	jpog::GetRootStateController().GetCurrentGameState().GetHUDState().SetHintMessage(text, 0.0f);
}

} // namespace

// It needs a building.
TObject* TSTDCALL ABalloonWaypointState::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL ABalloonWaypointState::CreateObjectInPlace(void*)
{
	return nullptr;
}

ABalloonWaypointState::ABalloonWaypointState(AUnit& building, Toshi::TNodeList<Waypoint>& waypoints)
    : m_rBuilding(building), m_rWaypoints(waypoints), m_fHeight((m_scfMinHeight + m_scfMaxHeight) / 2.0f),
      m_iMaxWaypoints(static_cast<int>(AConstants::GetFloatConstant(AConstantTypes::BalloonRideMaxWaypoints))),
      m_fMaxDistance(AConstants::GetFloatConstant(AConstantTypes::BalloonRideMaxDist))
{
}

ABalloonWaypointState::~ABalloonWaypointState() = default;

bool ABalloonWaypointState::ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map)
{
	return AScrollingState::ProcessInput(event, map);
}

bool ABalloonWaypointState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	switch (command)
	{
	case AGUICommands::COMMAND_PLACE:
		if (IsValidWaypointPos())
		{
			ASoundManager::GetInstance()->PlaySound(SOUND_PLACED);
			AddCurrentWaypoint();
			UpdateContextButtons();
		}
		return true;
	case AGUICommands::COMMAND_DELETE:
		DeleteLastWaypoint();
		ASoundManager::GetInstance()->PlaySound(SOUND_DELETED);
		UpdateContextButtons();
		return true;
	case AGUICommands::COMMAND_TAC_MAP_ACTIVATE:
		TransferControl(new ATacMapState);
		return true;
	case AGUICommands::COMMAND_FINISH:
		// If nothing handles that, the base class gets the first command too.
		return AGameState::ProcessCommand(AGUICommands::COMMAND_BACK, widget) ||
		       AGameState::ProcessCommand(command, widget);
	default:
		return AGameState::ProcessCommand(command, widget);
	}
}

bool ABalloonWaypointState::OnUpdate(float deltaTime)
{
	AScrollingState::OnUpdate(deltaTime);
	UpdateContextButtons();
	const auto showProblem = [this](int text)
	{
		ShowHint(Toshi::TSystem::GetLocale()->Get(text));
		SetWaypointValid(m_pCurrent, false);
	};
	if (m_rWaypoints.Count() >= m_iMaxWaypoints)
	{
		showProblem(TEXT_TOO_MANY);
	}
	else if (BalloonRideTooFar())
	{
		showProblem(TEXT_TOO_FAR);
	}
	else if (TooCloseToExistingWaypoint())
	{
		showProblem(TEXT_TOO_CLOSE);
	}
	else
	{
		SetWaypointValid(m_pCurrent, true);
		ShowHint(ALocale::FormatTags(TEXT_LENGTH, PPropertyValue(ALocale::FormatDistanceLong(CalcTotalDist())),
		                             PPropertyValue(ALocale::FormatDistanceLong(m_fMaxDistance))));
	}
	return true;
}

void ABalloonWaypointState::OnInsertion()
{
	AGameState::OnInsertion();
	GetHUDState().SetHUD(HUD_COMPONENTS);
	while (!m_rWaypoints.IsEmpty())
	{
		Waypoint* waypoint = m_rWaypoints.Begin();
		AUnitManager::GetUnitManager()->DestroyUnit(waypoint->m_pObject);
		m_rWaypoints.Remove(waypoint);
		delete waypoint;
	}
	SetAllWaypointsVisible(false);
	m_pCurrent = CreateWaypointUnit();
	ACamera* camera = ACameraManager::GetCameraManager()->GetActiveCamera();
	camera->SetDistance(camera->ConstMaxDistance(), true);
	camera->SetPitch(camera->ConstMaxPitch(), true);
	OnPreRenderEventHandler(this, nullptr, nullptr);
}

void ABalloonWaypointState::OnRemoval()
{
	AUnitManager::GetUnitManager()->DestroyUnit(m_pCurrent);
	m_pCurrent = nullptr;
	if (m_rWaypoints.Count() > 0)
	{
		auto& building = static_cast<AVisibleUnit&>(m_rBuilding);
		static_cast<AVisBalloonComponent*>(building.GetComponentExactly(AVisBalloonComponent::m_sClass))
		    ->SetPathComplete();
	}
	SetAllWaypointsVisible(true);
	AGameState::OnRemoval();
}

void ABalloonWaypointState::OnActivate()
{
	AScrollingState::OnActivate();
	UpdateContextButtons();
	m_fListDistance = CalcWaypointListDist();
	m_oPreRenderListener.Disconnect();
	m_oPreRenderListener.Connect(&jpog::GetPreRenderEmitter(), this, OnPreRenderEventHandler, 0);
}

void ABalloonWaypointState::OnDeactivate()
{
	m_oPreRenderListener.Disconnect();
	ShowHint(Toshi::TLString());
	AScrollingState::OnDeactivate();
}

void ABalloonWaypointState::MoveWaypointInput(float right, float forward)
{
	TVector3 forwards;
	TVector3 rightwards;
	const ACamera* camera = ACameraManager::GetCameraManager()->GetActiveCamera();
	camera->GetHorizontalForward(forwards);
	camera->GetHorizontalRight(rightwards);
	const float time = jpog::GetGameKernel()->GetScheduler()->GetCurrentTimeDelta();
	const TVector3 step = forwards * -time * forward * m_scfMaxSpeed + rightwards * time * right * m_scfMaxSpeed;
	SetCurrWaypointPos(m_vPosition + step);
}

void ABalloonWaypointState::SetCurrWaypointPos(const TVector3& position)
{
	m_vPosition = position;
	ASimJPTerrain* terrain = AParkManager::GetTerrain();
	terrain->ClampPositionToTerrain(m_vPosition);
	const float ground = std::max(m_scfSeaHeight, terrain->GetHeightField()->GetHeight(m_vPosition.x, m_vPosition.z));
	m_vPosition.y = -m_fHeight + -ground;
	TMath::Clip(m_vPosition.y, -m_scfSkyHeight, -ground);
	if (m_pCurrent)
		m_pCurrent->GetSteer().SetPosition(m_vPosition);
}

bool ABalloonWaypointState::OnPreRenderEvent(ARenderer*, ARenderer::PreRenderEvent*)
{
	if (m_pCurrent)
	{
		SetCurrWaypointPos(jpog::GetTarget()->GetTargettedTerrain());
		m_pCurrent->UpdateAesthetics(0.0f);
	}
	return true;
}

bool ABalloonWaypointState::OnPreRenderEventHandler(ABalloonWaypointState* state, ARenderer* renderer,
                                                    ARenderer::PreRenderEvent* event)
{
	return state->OnPreRenderEvent(renderer, event);
}

float ABalloonWaypointState::CalcWaypointListDist()
{
	TVector3 last = m_rBuilding.GetSteer().GetPosition();
	float distance = 0.0f;
	for (Waypoint* waypoint = m_rWaypoints.Begin(); waypoint != m_rWaypoints.End(); waypoint = waypoint->Next())
	{
		if (!waypoint->m_pObject)
			continue;
		const TVector3 position = waypoint->m_pObject->GetSteer().GetPosition();
		distance = (position - last).Magnitude() + distance;
		last = position;
	}
	return distance;
}

float ABalloonWaypointState::CalcTotalDist()
{
	if (!m_pCurrent)
		return m_fListDistance;
	const TVector3 building = m_rBuilding.GetSteer().GetPosition();
	const TVector3 last = m_rWaypoints.IsEmpty() ? building : m_rWaypoints.Last()->m_pObject->GetSteer().GetPosition();
	const TVector3 current = m_pCurrent->GetSteer().GetPosition();
	const float there = (current - last).Magnitude() + m_fListDistance;
	return (current - building).Magnitude() + there;
}

bool ABalloonWaypointState::TooCloseToExistingWaypoint()
{
	for (Waypoint* waypoint = m_rWaypoints.Begin(); waypoint != m_rWaypoints.End(); waypoint = waypoint->Next())
	{
		if (!waypoint->m_pObject)
			continue;
		TVector3 difference = waypoint->m_pObject->GetSteer().GetPosition();
		difference.Subtract(m_vPosition);
		if (difference.MagnitudeSq() < m_scfMinDistBetweenWaypoints * m_scfMinDistBetweenWaypoints)
			return true;
	}
	return false;
}

bool ABalloonWaypointState::BalloonRideTooFar()
{
	return CalcTotalDist() > m_fMaxDistance;
}

bool ABalloonWaypointState::IsValidWaypointPos()
{
	return !TooCloseToExistingWaypoint() && !BalloonRideTooFar() && m_rWaypoints.Count() < m_iMaxWaypoints &&
	       m_pCurrent;
}

void ABalloonWaypointState::DeleteLastWaypoint()
{
	if (!m_rWaypoints.IsEmpty())
	{
		Waypoint* waypoint = m_rWaypoints.Last();
		AUnitManager::GetUnitManager()->DestroyUnit(waypoint->m_pObject);
		m_rWaypoints.Remove(waypoint);
		delete waypoint;
	}
	m_fListDistance = CalcWaypointListDist();
}

void ABalloonWaypointState::AddCurrentWaypoint()
{
	auto* waypoint = new Waypoint(m_pCurrent);
	SetWaypointValid(m_pCurrent, true);
	m_rWaypoints.InsertTail(waypoint);
	m_pCurrent = CreateWaypointUnit();
	SetCurrWaypointPos(TVector3(m_vPosition));
	m_fListDistance = CalcWaypointListDist();
}

AUnitStaff* ABalloonWaypointState::CreateWaypointUnit() const
{
	auto* unit = static_cast<AUnitStaff*>(AUnitManager::GetUnitManager()->CreateUnit(
	    m_scoWaypointUnitName.GetString(0), TVector3::VEC_ZERO, TVector3::VEC_POSX));
	unit->SetDepot(&m_rBuilding);
	return unit;
}

void ABalloonWaypointState::UpdateContextButtons()
{
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_FINISH, AGUICommands::COMMAND_NONE,
	                                 IsValidWaypointPos() ? AGUICommands::COMMAND_PLACE : AGUICommands::COMMAND_NONE,
	                                 m_rWaypoints.Count() > 0 ? AGUICommands::COMMAND_DELETE
	                                                          : AGUICommands::COMMAND_NONE);
}

void ABalloonWaypointState::SetWaypointValid(AUnit* waypoint, bool isValid)
{
	if (!waypoint)
		return;
	AAnimatableObject* object = static_cast<AVisibleUnit*>(waypoint)->GetAnimatableObject();
	if (Toshi::TGFXFileInstanceObject* model = object->GetModelInstance()->m_pInstanceNode->GetInstance())
		model->GetTransformObject()->SetParent(
		    jpog::GetSceneLights(isValid ? jpog::LIGHTS_MODELS : jpog::LIGHTS_INVALID));
}

void ABalloonWaypointState::SetAllWaypointsVisible(bool isVisible)
{
	const Toshi::TPCString name = Toshi::TSystem::GetCStringPool()->Get("waypoint");
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
		if (unit->GetTypeInfo()->GetTypeName() == name && !unit->IsDying())
			static_cast<AVisibleUnit*>(unit)->SetVisible(isVisible);
}
