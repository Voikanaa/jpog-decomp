#include "game/AUnitMaintenanceState.h"

#include "game/ABlockPath.h"
#include "game/ACommonBuildingComponent.h"
#include "game/AGUISystem.h"
#include "game/ALocale.h"
#include "game/AParkManager.h"
#include "game/ASoundManager.h"
#include "game/ASteer.h"
#include "game/ASteerManager.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitManager.h"
#include "game/AUnitRepairPopup.h"
#include "game/AUnitSelection.h"
#include "game/AWallManager.h"
#include "game/AWallUnitNode.h"
#include "ppropertyparser/PPropertyValue.h"
#include "simjpterrain/ASimJPTerrain.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/math/TVector2.h"
#include "toshi/kernel/math/TVector3.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;
using Toshi::TVector2;
using Toshi::TVector3;

JPOG_DEFINE_NO_STATICS(AUnitMaintenanceState)
JPOG_DEFINE_CLASS_COMMON(AUnitMaintenanceState, AFollowState)

namespace
{

constexpr auto HUD_COMPONENTS = static_cast<AGUIGameHUD::HUDComponents>(0x4414B);
constexpr float REPAIRED_HEALTH = 50.0f;
constexpr auto HEAL_REPAIR = static_cast<AUnit::UnitHealType>(1); // our name
constexpr int SOUND_DESTROYED = 5;
constexpr int TEXT_HEADING = 0x1009;
constexpr int TEXT_QUESTION = 0x1402;
constexpr int REFUND = 2000; // what the question says; the player gets nothing
constexpr float MAX_DIRECTION_ERROR = 0.01f;

AUnitBuilding& GetSelectedBuilding()
{
	return static_cast<AUnitBuilding&>(*AParkManager::GetUnitSelection()->GetSelectedUnit());
}

// The eWallDirEnum of a direction, or WALLDIR_COUNT if it is another one.
int FindDirection(const TVector3& facing)
{
	for (int i = 0; i < WALLDIR_COUNT; ++i)
	{
		TVector2 direction = ABlockPath::m_avDir[i];
		direction.Normalise();
		TVector2 difference = TVector2(facing.x, facing.z) - direction;
		difference.Abs();
		if (difference.x < MAX_DIRECTION_ERROR && difference.y < MAX_DIRECTION_ERROR)
			return i;
	}
	return WALLDIR_COUNT;
}

// Removes the gate or other building from its fence. False if it isn't in one.
bool DestroyWallOf(const TVector3& position, const TVector3& facing)
{
	int direction = FindDirection(facing);
	if (direction == WALLDIR_COUNT)
		return false;
	direction = (direction + 2) % WALLDIR_COUNT; // the fence goes across
	const TVector2& offset = ABlockPath::m_avDir[direction];
	AWallManager& walls = *AParkManager::GetWallManager();
	AWallUnitNode* wall =
	    walls.GetWall(static_cast<int>(-offset.x + position.x), static_cast<int>(-offset.y + position.z),
	                  static_cast<eWallDirEnum>(direction), false);
	if (wall == nullptr)
		return false;
	walls.DestroyWall(wall, true, false);
	return true;
}

} // namespace

// It needs a unit.
TObject* TSTDCALL AUnitMaintenanceState::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL AUnitMaintenanceState::CreateObjectInPlace(void*)
{
	return nullptr;
}

AUnitMaintenanceState::AUnitMaintenanceState(Toshi::TManagedPtr<AUnitProxy> unit) : AFollowState(unit)
{
	m_pDialog = static_cast<AUnitDialog*>(AGUISystem::GetGUISystem()->GetCachedGameDialog(&AUnitRepairPopup::m_sClass));
	m_pDialog->AttachUnit(unit);
}

AUnitMaintenanceState::~AUnitMaintenanceState() = default;

bool AUnitMaintenanceState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	switch (command)
	{
	case AGUICommands::COMMAND_CLEAN_NOW:
		GetSelectedBuilding().GetCommonBuildingComponent()->SetCleanNowRequest(true);
		return true;
	case AGUICommands::COMMAND_REPAIR:
		GetSelectedBuilding().HealUnit(REPAIRED_HEALTH, HEAL_REPAIR, nullptr);
		return true;
	case AGUICommands::COMMAND_DEMOLISH:
	{
		const PPropertyValue name(GetSelectedBuilding().GetScreenName());
		auto* popup = new AMessagePopupState(Toshi::TSystem::GetLocale()->Get(TEXT_HEADING),
		                                     ALocale::FormatTags(TEXT_QUESTION, name, PPropertyValue(REFUND)), false,
		                                     AGUICommands::COMMAND_YES, AGUICommands::COMMAND_NO,
		                                     AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE, false, 60.0f);
		m_oPopupListener.Connect(&popup->GetResponseEmitter(), this, OnDemolishResponse, 0);
		TransferControl(popup);
		return true;
	}
	default:
		return AGameState::ProcessCommand(command, widget);
	}
}

bool AUnitMaintenanceState::OnUpdate(float deltaTime)
{
	return AFollowState::OnUpdate(deltaTime);
}

void AUnitMaintenanceState::OnInsertion()
{
	AFollowState::OnInsertion();
	GetHUDState().SetHUD(HUD_COMPONENTS);
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_BACK,
	                                 m_pDialog->IsA(AUnitCleanPopup::m_sClass) ? AGUICommands::COMMAND_CLEAN_NOW
	                                                                           : AGUICommands::COMMAND_NONE,
	                                 AGUICommands::COMMAND_REPAIR, AGUICommands::COMMAND_NONE);
	AGUISystem::GetGUISystem()->ActivateDialog(m_pDialog, AGUISystem::DIALOG_POPUP);
}

void AUnitMaintenanceState::OnRemoval()
{
	AGUISystem::GetGUISystem()->DeactivateDialog(m_pDialog);
	AFollowState::OnRemoval();
}

void AUnitMaintenanceState::OnActivate()
{
	if (AFollowState::GetSelectedUnit())
		AFollowState::OnActivate();
	else
		RemoveSelf();
}

void AUnitMaintenanceState::OnDeactivate()
{
	AFollowState::OnDeactivate();
}

bool TSTDCALL AUnitMaintenanceState::OnDemolishResponse(AUnitMaintenanceState* state, AMessagePopupState* popup,
                                                        AMessagePopupState::ResponseEvent* event)
{
	AUnit* unit = state->AFollowState::GetSelectedUnit();
	if (event->m_eCommand == AGUICommands::COMMAND_YES && unit)
	{
		const TVector3 position = unit->GetSteer().GetPosition();
		const TVector2& halfSize = static_cast<AUnitBuilding*>(unit)->GetHalfFootPrint();
		const auto left = static_cast<unsigned int>(static_cast<int>(-halfSize.x + position.x));
		const auto top = static_cast<unsigned int>(static_cast<int>(-halfSize.y + position.z));
		const auto right = static_cast<unsigned int>(static_cast<int>(halfSize.x + position.x));
		const auto bottom = static_cast<unsigned int>(static_cast<int>(halfSize.y + position.z));
		ASteerManager::GetSteerManager()->UpdatePathfinding(left, top, right, bottom, false);
		if (!DestroyWallOf(position, unit->GetSteer().GetFacingDir()))
		{
			AUnitManager::GetUnitManager()->DestroyUnit(unit);
			for (unsigned int z = top; z <= bottom; z += ASimJPTerrain::s_uiTerrainUIBlockSize)
				for (unsigned int x = left; x <= right; x += ASimJPTerrain::s_uiTerrainUIBlockSize)
					AParkManager::GetTerrain()->SetUIFlags(x, z, 0);
		}
		ASoundManager::GetInstance()->PlaySound(SOUND_DESTROYED);
	}
	popup->RemoveSelf();
	return false;
}
