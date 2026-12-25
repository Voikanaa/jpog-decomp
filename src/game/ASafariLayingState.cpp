#include "game/ASafariLayingState.h"

#include "game/ABuildingAnimationSystem.h"
#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/AConstants.h"
#include "game/ALocale.h"
#include "game/AParkManager.h"
#include "game/APlayerInfo.h"
#include "game/APositionArrow.h"
#include "game/ARootStateController.h"
#include "game/ASafariNetwork.h"
#include "game/ASafariNetworkManager.h"
#include "game/ASafariPoint.h"
#include "game/ASafariSteer.h"
#include "game/ASoundManager.h"
#include "game/ATarget.h"
#include "game/ATerrainSelection.h"
#include "game/AUnitBuilding.h"
#include "game/AWallManager.h"
#include "game/AWallUnitNode.h"
#include "game/Ground.h"
#include "game/ParkState.h"
#include "ppropertyparser/PPropertyValue.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/DefineClass.h"

#include <cmath>

using Toshi::TClass;
using Toshi::TMath;
using Toshi::TObject;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_NO_STATICS(ASafariLayingState)
JPOG_DEFINE_CLASS_COMMON(ASafariLayingState, AScrollingState)

const float ASafariLayingState::m_fGateAnimationTime = 5.0f;

namespace
{

constexpr auto HUD_COMPONENTS = static_cast<AGUIGameHUD::HUDComponents>(0x5704B);
constexpr auto MONEY_TYPE = static_cast<APlayerInfo::MoneyType>(5);
constexpr unsigned int MATERIAL_SAFARI_POINT = 4;
constexpr int NUM_COSTS = 10; // that are allocated at once
constexpr float GATE_COST = 20000.0f;
constexpr float CELL_SIZE = 8.0f;
constexpr float ENTRY_SNAP_DISTANCE = 20.0f;
constexpr float ARROW_DISTANCE = 70.0f; // where the arrow can be seen
constexpr float ENTRY_TOLERANCE = 2.0f;

enum Sound : int
{
	SOUND_DONE = 3,
	SOUND_PLACED = 0xA,
	SOUND_BLOCKED = 0xB
};

enum Text : int
{
	TEXT_LENGTH = 0x1470,
	TEXT_START = 0x1472,
	TEXT_TOO_LONG = 0x1473
};

bool IsWithin(const TVector2& a, const TVector2& b, float distance)
{
	return std::fabs(-b.x + a.x) <= distance && std::fabs(-b.y + a.y) <= distance;
}

unsigned int GetOppositeDirection(unsigned int direction)
{
	const unsigned int opposite = direction + 4;
	return opposite <= 7 ? opposite : opposite % 7 - 1;
}

void ShowHint(const Toshi::TLString& text)
{
	jpog::GetRootStateController().GetCurrentGameState().GetHUDState().SetHintMessage(text, 0.0f);
}

} // namespace

// The piece from the start to the target.
struct jpog::SafariPathPreview
{
	ASafariLayingState& state;

	bool IsAtEntry() const { return IsWithin(state.m_vTarget, state.m_vEntry, ENTRY_TOLERANCE); }

	void Update() const
	{
		const auto x = static_cast<unsigned int>(TMath::RoundToInt(state.m_vTarget.x));
		const auto z = static_cast<unsigned int>(TMath::RoundToInt(state.m_vTarget.y));
		float height = 0.0f;
		const bool isDeep = AParkManager::GetTerrain()->IsWater(x, z) && ASafariSteer::IsDeepWater(x, z, height);
		TVector2 target = state.m_vTarget;
		if (!isDeep &&
		    state.m_oPath.Initialise(state.m_vStart, target, state.m_vEntry, ASafariNetwork::s_fMaxLengthScale,
		                             state.m_uiDirection, state.m_uiEndDirection, IsAtEntry()))
		{
			state.SetFlag(ASafariLayingState::FLAG_HAS_PATH);
			state.m_pCost->m_fRoad = static_cast<float>(state.m_oPath.GetLengthInUIBlocks()) *
			                         AConstants::GetFloatConstant(AConstantTypes::JeepCostPerMeter);
			const auto maxLength = static_cast<float>(AConstants::GetIntConstant(AConstantTypes::MaxSafariPathLength));
			const float length = state.ComputePathLength();
			if (length >= maxLength)
			{
				state.SetFlag(ASafariLayingState::FLAG_TOO_LONG);
				state.RemoveFlag(ASafariLayingState::FLAG_HAS_PATH);
				ShowHint(Toshi::TSystem::GetLocale()->Get(TEXT_TOO_LONG));
			}
			else
			{
				state.RemoveFlag(ASafariLayingState::FLAG_TOO_LONG);
				ShowHint(ALocale::FormatTags(TEXT_LENGTH, PPropertyValue(ALocale::FormatDistanceLong(length)),
				                             PPropertyValue(ALocale::FormatDistanceLong(maxLength))));
			}
			if (state.IsFlag(ASafariLayingState::FLAG_UNDONE))
				state.SetFlag(ASafariLayingState::FLAG_TARGET_MOVED | ASafariLayingState::FLAG_PATH_CHANGED);
		}
		else
		{
			state.RemoveFlag(ASafariLayingState::FLAG_HAS_PATH);
		}
		state.RemoveFlag(ASafariLayingState::FLAG_UNDONE);
	}

	void Show() const
	{
		const TVector3& valid = AConstants::GetVector3Constant(AConstantTypes::DecalColourSafariPointValid);
		const TVector3& invalid = AConstants::GetVector3Constant(AConstantTypes::DecalColourSafariPointInvalid);
		if (state.IsFlag(ASafariLayingState::FLAG_SHOW_GATE) && state.IsFlag(ASafariLayingState::FLAG_HAS_PATH))
			state.AddDecal(state.m_vGate,
			               AConstants::GetVector3Constant(AConstantTypes::DecalColourSafariPointSingular));
		if (state.m_vStart.IsEqual(state.m_vTarget))
		{
			state.MoveDecalsToEmptyList();
			state.AddDecal(state.m_vStart, invalid);
		}
		else if (state.IsFlag(ASafariLayingState::FLAG_HAS_PATH))
		{
			state.m_oPath.Reset();
			state.MoveDecalsToEmptyList();
			do
			{
				if (!state.m_vStart.IsEqual(state.m_oPath.GetCurrent()))
					state.AddDecal(state.m_oPath.GetCurrent(), valid);
			} while (!state.m_oPath.Pop());
		}
		else
		{
			// A straight line.
			TVector2 step = state.m_vTarget - state.m_vStart;
			step.Normalise();
			step.Multiply(CELL_SIZE);
			state.MoveDecalsToEmptyList();
			TVector2 position(state.m_vStart.x + step.x, state.m_vStart.y + step.y);
			while (std::fabs(position.x + -state.m_vTarget.x) >= CELL_SIZE ||
			       std::fabs(-state.m_vTarget.y + position.y) >= CELL_SIZE)
			{
				state.AddDecal(position, invalid);
				position.Set(position.x + step.x, position.y + step.y);
			}
		}
	}
};

// It needs a network.
TObject* TSTDCALL ASafariLayingState::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL ASafariLayingState::CreateObjectInPlace(void*)
{
	return nullptr;
}

ASafariLayingState::ASafariLayingState()
{
	Init();
}

ASafariLayingState::ASafariLayingState(ASafariNetwork* network, TVector2& start, TVector2& end, unsigned int& direction)
    : m_pNetwork(network), m_uiDirection(direction), m_uiEndDirection(GetOppositeDirection(direction)), m_vStart(start),
      m_vEntry(end), m_vFirstStart(start), m_uiFirstDirection(direction)
{
	Init();
	m_pArrow->SetPosition(m_vEntry);
}

ASafariLayingState::~ASafariLayingState()
{
	m_pArrow.reset();
	DestroyDecals();
}

void ASafariLayingState::Init()
{
	m_pArrow = std::make_unique<APositionArrow>();
	m_pArrow->SetTerrainHeightOffset(AConstants::GetFloatConstant(AConstantTypes::SafariEntryHelperHeightOffset));
	m_pArrow->SetWaveFreq(AConstants::GetFloatConstant(AConstantTypes::SafariEntryHelperPeriod));
	m_pArrow->SetWaveAmplitude(AConstants::GetFloatConstant(AConstantTypes::SafariEntryHelperAmplitude));
	SetFlag(FLAG_2 | FLAG_TARGET_MOVED);
	AllocateDecals();
	AllocateCostStack();
	m_pTopCost = m_pCost = m_oCosts.Begin();
	CostListPush();
}

bool ASafariLayingState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	switch (command)
	{
	case AGUICommands::COMMAND_PLACE:
		if (!IsFlag(FLAG_HAS_PATH) || IsFlag(FLAG_TOO_LONG))
		{
			ASoundManager::GetInstance()->PlaySound(SOUND_BLOCKED);
			return true;
		}
		m_pNetwork->CreateRoad(m_vStart, m_vTarget, m_vEntry, m_uiDirection, m_uiEndDirection,
		                       jpog::SafariPathPreview{*this}.IsAtEntry());
		m_vStart = m_vTarget;
		m_uiDirection = m_pNetwork->GetLastKnownDir();
		ASoundManager::GetInstance()->PlaySound(SOUND_PLACED);
		SetFlag(FLAG_2 | FLAG_PATH_CHANGED);
		m_fGateCost += m_pCost->m_fGates;
		m_fRoadCost += m_pCost->m_fRoad;
		CostListPush();
		if (m_vStart.IsEqual(m_vEntry))
		{
			AParkManager::GetPlayerInfo()->HaveCost(TMath::RoundToInt(m_fGateCost), MONEY_TYPE);
			ASoundManager::GetInstance()->PlaySound(SOUND_DONE);
			RemoveSelf();
		}
		return true;
	case AGUICommands::COMMAND_DELETE:
		if (!m_pNetwork->UndoLastSegment(m_vStart, m_uiDirection))
		{
			m_vStart = m_vFirstStart;
			m_uiDirection = m_uiFirstDirection;
			SetFlag(FLAG_UNDONE);
		}
		CostListPop();
		m_fGateCost -= m_pCost->m_fGates;
		m_fRoadCost -= m_pCost->m_fRoad;
		SetFlag(FLAG_TARGET_MOVED | FLAG_PATH_CHANGED);
		return true;
	case AGUICommands::COMMAND_BACK:
		RemoveSelf();
		return true;
	default:
		return AGameState::ProcessCommand(command, widget);
	}
}

bool ASafariLayingState::OnUpdate(float deltaTime)
{
	UpdateGarageEntryHelper(deltaTime);
	m_pNetwork->RenderNetwork();
	const bool result = AScrollingState::OnUpdate(deltaTime);

	m_vTarget.SetXZFromVector3(jpog::GetTarget()->GetTargettedTerrain());
	ASafariPath::MakePositionValid(m_vTarget, ABlockPath::sm_uiRoadBlockSize);
	AParkManager::GetTerrain()->ClampPositionToTerrain(m_vTarget);
	SnapToGarageEntry(m_vTarget);
	if (m_vLastTarget.IsEqual(m_vTarget))
		RemoveFlag(FLAG_TARGET_MOVED);
	else
		SetFlag(FLAG_TARGET_MOVED);
	m_vLastTarget = m_vTarget;

	if (IsFlag(FLAG_TARGET_MOVED) || IsFlag(FLAG_UNDONE))
		jpog::SafariPathPreview{*this}.Update();
	RemoveFlag(FLAG_PATH_CHANGED);
	jpog::SafariPathPreview{*this}.Show();
	return result;
}

void ASafariLayingState::OnInsertion()
{
	AGameState::OnInsertion();
	ACamera* camera = ACameraManager::GetCameraManager()->GetActiveCamera();
	camera->GotoMaxHeight();
	camera->SetFocalPoint(TVector3(m_vEntry.x, camera->GetFocalPoint().y, m_vEntry.y), true);
}

void ASafariLayingState::OnRemoval()
{
	AGameState::OnRemoval();
	if (m_pNetwork && !m_pNetwork->IsNetworkComplete(m_vStart, m_vEntry))
		m_pNetwork->ResetNetwork();
	AParkManager::GetSafariNetworkManager()->RefreshTerrainFlags();
}

void ASafariLayingState::OnActivate()
{
	AScrollingState::OnActivate();
	GetHUDState().SetHUD(HUD_COMPONENTS);
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_BACK, AGUICommands::COMMAND_DELETE,
	                                 AGUICommands::COMMAND_PLACE, AGUICommands::COMMAND_NONE);
	ShowHint(Toshi::TSystem::GetLocale()->Get(TEXT_START));
}

void ASafariLayingState::OnDeactivate()
{
	AScrollingState::OnDeactivate();
	ShowHint(Toshi::TLString());
}

void ASafariLayingState::Render()
{
	RenderGarageEntryHelper();
	ARootState::Render();
}

float ASafariLayingState::ComputePathLength()
{
	return m_oPath.GetLengthInMeters() + m_pNetwork->GetPathLengthInMeters();
}

bool ASafariLayingState::IsFlag(unsigned char flag)
{
	return (m_uiFlags & flag) == flag;
}

void ASafariLayingState::SetFlag(unsigned char flag)
{
	m_uiFlags = static_cast<unsigned char>(m_uiFlags | flag);
}

void ASafariLayingState::RemoveFlag(unsigned char flag)
{
	m_uiFlags = static_cast<unsigned char>(m_uiFlags & ~flag);
}

void ASafariLayingState::AddDecal(TVector2& position, const TVector3& colour)
{
	AParkManager::GetTerrainSelection()->AddUIFootPrint(
	    static_cast<unsigned int>(static_cast<int>(position.x)),
	    static_cast<unsigned int>(static_cast<int>(position.y)), static_cast<ATerrainSelection::eUIRot>(0),
	    AConstants::GetFloatConstant(AConstantTypes::DecalSafariPointPlacingHalfWidth), colour,
	    jpog::GetGameMaterial(MATERIAL_SAFARI_POINT));
}

void ASafariLayingState::AllocateDecals()
{
}

void ASafariLayingState::DestroyDecals()
{
	for (ADecalNode* node = m_oDecals.Begin(); node != m_oDecals.End(); node = node->Next())
	{
		jpog::DestroyDecal(node->m_pDecal);
		node->m_pDecal = nullptr;
	}
	m_oDecals.DeleteAll();
}

void ASafariLayingState::MoveDecalsToEmptyList()
{
	while (!m_oDecals.IsEmpty())
	{
		ADecalNode* node = m_oDecals.Last();
		m_oDecals.Remove(node);
		jpog::DestroyDecal(node->m_pDecal);
		node->m_pDecal = nullptr;
		m_oFreeDecals.InsertTail(node);
	}
}

AWallUnitNode* ASafariLayingState::GetWall(unsigned int x, unsigned int z)
{
	return AParkManager::GetWallManager()->GetWall(static_cast<int>(x), static_cast<int>(z), WALLDIR_POSZ, true);
}

AWallUnitNode* ASafariLayingState::WallToGate(AWallUnitNode* wall)
{
	AWallUnitNode* gate =
	    AParkManager::GetWallManager()->ChangeWallIntoAddon(wall, AWallManager::WALLADDON_GATE, false, nullptr);
	AParkManager::GetBuildingAnimSys()->AddBuilding(gate->GetAddonUnit(),
	                                                ABuildingAnimationSystem::BUILDINGANIM_PLACED);
	return gate;
}

bool ASafariLayingState::IsPositionObstructed(TVector2& position)
{
	const ASimJPTerrain& terrain = *AParkManager::GetTerrain();
	const auto x = static_cast<unsigned int>(TMath::RoundToInt(position.x));
	const auto z = static_cast<unsigned int>(TMath::RoundToInt(position.y));
	return terrain.IsBuilding(x, z) || terrain.IsFence(x, z) || terrain.IsWater(x, z);
}

AWallUnitNode* ASafariLayingState::GateExists(const TVector2& position)
{
	return AParkManager::GetWallManager()->GetAddonAtPos(TMath::RoundToInt(position.x), TMath::RoundToInt(position.y));
}

void ASafariLayingState::PlaceGate(const TVector2& position)
{
	AWallUnitNode* wall = GetWall(static_cast<unsigned int>(TMath::RoundToInt(position.x)),
	                              static_cast<unsigned int>(TMath::RoundToInt(position.y)));
	AWallUnitNode* gate = GateExists(position);
	if (!gate)
		gate = WallToGate(wall);
	AUnit* unit = gate->GetAddonUnit();

	const int count = m_pNetwork->GetWaypointCount();
	ASafariPoint* last = m_pNetwork->GetSafariPoint(count - 1);
	ASafariPoint* before = m_pNetwork->GetSafariPoint(count - 3);
	before->AddAnimationLink(unit, "door1_up", 0.0f);
	before->AddAnimationLink(unit, "door2_up", 0.0f);
	before->SetLinkedToGate(true);
	before->SetVehicleShouldReduceSpeed(true);
	last->AddAnimationLink(unit, "door1_dn", 0.0f);
	last->AddAnimationLink(unit, "door2_dn", 0.0f);
	last->SetVehicleShouldReduceSpeed(true);
	m_pCost->m_fGates += GATE_COST;
}

void ASafariLayingState::AllocateCostStack()
{
	for (int i = 0; i < NUM_COSTS; ++i)
		m_oCosts.InsertTail(new jpog::SafariCost);
}

void ASafariLayingState::CostListPush()
{
	m_pTopCost = m_pTopCost->Next();
	if (m_pTopCost == m_oCosts.Last())
		AllocateCostStack();
	m_pCost = m_pTopCost;
}

void ASafariLayingState::CostListPop()
{
	if (m_pTopCost == m_oCosts.Begin())
		return;
	m_pTopCost = m_pTopCost->Prev();
	m_pCost = m_pTopCost;
}

void ASafariLayingState::SnapToGarageEntry(TVector2& position)
{
	if (IsWithin(position, m_vEntry, ENTRY_SNAP_DISTANCE))
		position = m_vEntry;
}

void ASafariLayingState::UpdateGarageEntryHelper(float deltaTime)
{
	m_pArrow->Update(deltaTime);
	const bool isNear = IsWithin(m_vTarget, m_vEntry, ARROW_DISTANCE);
	if (m_pArrow->IsVisible() != isNear)
		m_pArrow->SetVisible(isNear);
}

void ASafariLayingState::RenderGarageEntryHelper()
{
	if (!m_pArrow->IsVisible())
		return;
	const bool isAtEntry = m_vEntry.IsEqual(m_vTarget);
	const auto setValid = [this](bool isValid)
	{
		m_pArrow->SetSceneGraphGroup(
		    static_cast<AGameController::SCENEGRAPHMODELGROUPS>(isValid ? jpog::LIGHTS_VALID : jpog::LIGHTS_INVALID));
		m_bIsArrowValid = isValid;
	};
	if (isAtEntry && IsFlag(FLAG_HAS_PATH) && !m_bIsArrowValid)
		setValid(true);
	else if (!isAtEntry && m_bIsArrowValid)
		setValid(false);
	m_pArrow->Render();
}
