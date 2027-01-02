#include "game/ACorporateInfo.h"
#include "game/AFeatureInfo.h"
#include "game/AFloraPlacementState.h"
#include "game/AFossilHuntGround.h"
#include "game/AFossilHuntGroundSet.h"
#include "game/AFossilHuntManager.h"
#include "game/AHeadOfficePerformanceData.h"
#include "game/AMission.h"
#include "game/AMissionController.h"
#include "game/AModalDialogState.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/APhotoAlbum.h"
#include "game/APhotoAlbumDialog.h"
#include "game/APhotoAnalyser.h"
#include "game/APlayerInfo.h"
#include "game/APositionArrow.h"
#include "game/AResearchManager.h"
#include "game/ARootStateController.h"
#include "game/ASaveData.h"
#include "game/AUnitInfoState.h"
#include "game/AWallManager.h"
#include "game/ParkState.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TWString.h"

using Toshi::TCString;
using Toshi::TPCString;
using Toshi::TSystem;

// The functions of missions for photos, and those that the parser uses for the settings of a mission file.

// The kinds of requirements for photos.
const TCString AMission::sm_sMetAllPhotoRequirements("MetAllPhotoRequirements");
const TCString AMission::sm_sPhotoOfDinosaur("PhotoOfDinosaur");
const TCString AMission::sm_sPhotoOfDinosaurInState("PhotoOfDinosaurInState");
const TCString AMission::sm_sTakenPhotoOfDinosaur("TakenPhotoOfDinosaur");
const TCString AMission::sm_sTakenPhotoOfDinosaurInState("TakenPhotoOfDinosaurInState");
const TCString AMission::sm_sLastPhotoWasOfDinosaur("LastPhotoWasOfDinosaur");

namespace
{

TPCString GetPooled(const AParam& name)
{
	return TSystem::GetCStringPool()->Get(name.GetString());
}

bool IsKind(const AParams& arguments, const TCString& kind)
{
	return arguments.GetParam(0).GetString().CompareNoCase(kind.GetString(0), -1) == 0;
}

APhotoAlbum& GetAlbum()
{
	return *AParkManager::GetPhotoAlbum();
}

} // namespace

bool AMission::AddPhotoRequirementDinosaur(const TCString& species, const int& count)
{
	GetAlbum().AddPhotoObjective(species, count);
	return true;
}

bool AMission::AddPhotoRequirementDinosaurInState(const TCString& species, const TCString& state, const int& count)
{
	GetAlbum().AddPhotoObjective(species, state, count);
	return true;
}

bool AMission::HasCompletedPhotoRequirements()
{
	return GetAlbum().HasMetRequirements();
}

bool AMission::IsPhotoRequirementMetDinosaur(const TCString& species, const int& count)
{
	int taken = 0;
	return GetAlbum().HasTakenPhotoOfDinosaurType(species, taken, 0, -1) && taken >= count;
}

bool AMission::IsPhotoRequirementMetDinosaurInState(const TCString& species, const TCString& state, const int& count)
{
	int taken = 0;
	return GetAlbum().HasTakenPhotoOfDinosaurType(species, state, taken) && taken >= count;
}

AParam AMission::AddRequirement(const AParams& arguments, AParams&)
{
	if (IsKind(arguments, sm_sPhotoOfDinosaur))
		AddPhotoRequirementDinosaur(arguments.GetParam(1).GetString(), arguments.GetParam(2).GetInt32());
	else if (IsKind(arguments, sm_sPhotoOfDinosaurInState))
		AddPhotoRequirementDinosaurInState(arguments.GetParam(1).GetString(), arguments.GetParam(2).GetString(),
		                                   arguments.GetParam(3).GetInt32());
	return true;
}

AParam AMission::RemoveRequirement(const AParams& arguments, AParams&)
{
	if (IsKind(arguments, sm_sPhotoOfDinosaur))
		GetAlbum().RemovePhotoObjective(arguments.GetParam(1).GetString());
	else if (IsKind(arguments, sm_sPhotoOfDinosaurInState))
		GetAlbum().RemovePhotoObjective(arguments.GetParam(1).GetString(), arguments.GetParam(2).GetString());
	return true;
}

AParam AMission::HasCompletedRequirement(const AParams& arguments, AParams& variables)
{
	if (IsKind(arguments, sm_sMetAllPhotoRequirements))
		return HasCompletedPhotoRequirements();
	if (IsKind(arguments, sm_sTakenPhotoOfDinosaur))
	{
		const int first = arguments.NumParams() < 4 ? 0 : jpog::MissionHelpers::GetVarInt(arguments, 3, variables);
		const int second = arguments.NumParams() < 5 ? -1 : jpog::MissionHelpers::GetVarInt(arguments, 4, variables);
		int taken = 0;
		return GetAlbum().HasTakenPhotoOfDinosaurType(arguments.GetParam(1).GetString(), taken, first, second) &&
		       taken >= arguments.GetParam(2).GetInt32();
	}
	if (IsKind(arguments, sm_sTakenPhotoOfDinosaurInState))
		return IsPhotoRequirementMetDinosaurInState(
		    arguments.GetParam(1).GetString(), arguments.GetParam(2).GetString(), arguments.GetParam(3).GetInt32());
	if (IsKind(arguments, sm_sLastPhotoWasOfDinosaur) && GetAlbum().PhotoCount() > 0)
	{
		int count = 0;
		APhotoAlbum::APhoto* photo = GetAlbum().GetCurrentPhoto();
		return photo && photo->HasDinosaur(arguments.GetParam(1).GetString(), count);
	}
	return false;
}

// Whether there are enough photos of dinosaurs that do something.
AParam AMission::TakenPhotoOfDinosaur(const AParams& arguments, AParams&)
{
	const auto state = m_oPhotoStates.Find(GetPooled(arguments.GetParam(0)));
	int taken = 0;
	if (state.IsOver() ||
	    !GetAlbum().HasTakenPhotoOfDinosaur(state->second, taken)) // the original doesn't check the name
		return false;
	return taken >= arguments.GetParam(1).GetInt32();
}

AParam AMission::SetMaximumPhotos(const AParams& arguments, AParams&)
{
	GetAlbum().SetMaxPhotoCount(arguments.GetParam(0).GetInt32());
	return true;
}

AParam AMission::SetObjectiveScore(const AParams& arguments, AParams& variables)
{
	GetAlbum().SetObjectiveScore(jpog::MissionHelpers::GetVarInt(arguments, 0, variables));
	return true;
}

// The same as GetPhotosUsed, in spite of the name.
AParam AMission::GetPhotosAvailable(const AParams&, AParams&)
{
	return GetAlbum().PhotoCount();
}

AParam AMission::GetPhotosUsed(const AParams&, AParams&)
{
	return GetAlbum().PhotoCount();
}

AParam AMission::GetTotalPhotoScore(const AParams&, AParams&)
{
	return GetAlbum().GetAccumulatedPhotoScores();
}

AParam AMission::ResetPhotoAlbum(const AParams&, AParams&)
{
	GetAlbum().ResetAlbum(true);
	return true;
}

AParam AMission::SetPhotoAnalyserParam(const AParams& arguments, AParams& variables)
{
	GetAlbum().GetPhotoAnalyser()->SetParam(arguments, variables);
	return true;
}

// A script calls it until it gives true: the player has closed the dialog.
AParam AMission::ShowPhotoAlbumDialog(const AParams&, AParams&)
{
	const ARootState& current = jpog::GetRootStateController().GetCurrentGameState();
	if (current.IsA(AModalDialogState::m_sClass) || current.IsA(AUnitInfoState::m_sClass))
		return false;
	if (m_uiFlags & FLAG_DIALOG_OPEN)
		return false;
	if (m_uiFlags & FLAG_DIALOG_CLOSED)
	{
		m_uiFlags &= ~static_cast<unsigned int>(FLAG_DIALOG_CLOSED);
		return true;
	}
	if (!GetAlbum().IsPhotoAlbumDialogEnabled()) // the original makes the state first and leaks it
		return true;
	GetAlbum().CacheAllPhotosTextures();
	auto* state = new AModalDialogState(&APhotoAlbumDialog::m_sClass);
	auto* dialog = static_cast<APhotoAlbumDialog*>(jpog::GetDialog(*state));
	dialog->AttachPhotoAlbum(&GetAlbum());
	jpog::GetRootStateController().GetCurrentGameState().TransferControl(state);
	m_oDialogListener.Disconnect(); // Quirk `mission-dialog-twice`
	m_oDialogListener.Connect(&dialog->GetActivationEmitter(), this, OnCloseGameDialog, 0);
	m_uiFlags |= FLAG_DIALOG_OPEN;
	return false;
}

// The player can choose the mission from now on. The argument is its file without the extension.
AParam AMission::UnlockMission(const AParams& arguments, AParams&)
{
	AMissionController& missions = *AMissionController::GetInstance();
	TCString file(arguments.GetParam(0).GetString());
	file.Concat(".mis", -1);
	const int mission = missions.FindMissionForFilename(file);
	if (mission >= 0)
		missions.SetMissionOpen(mission);
	return true;
}

AParam AMission::SetMissionWon(const AParams&, AParams&)
{
	AMissionController::GetInstance()->SetMissionComplete(-1, true);
	return true;
}

AParam AMission::RemoveBuildingArrow(const AParams&, AParams&)
{
	m_pArrow->SetVisible(false);
	return true;
}

AParam AMission::SendVisitors(const AParams&, AParams&)
{
	AParkManager::GetParkInfo()->m_fNextArrivalTime = 0.0f;
	return true;
}

AParam AMission::FencesUpgraded(const AParams&, AParams&)
{
	return AWallManager::sm_bUpgradeDone;
}

AParam AMission::TreesPlanted(const AParams&, AParams&)
{
	return AFloraPlacementState::sm_TreesPlaced;
}

AParam AMission::GetIngenCEO(const AParams&, AParams&)
{
	return static_cast<int>(AParkManager::GetCorporateInfo()->GetCurrentCEO());
}

AParam AMission::GetVisitorCount(const AParams&, AParams&)
{
	return AParkManager::GetParkInfo()->GetVisitorPopulation();
}

// These do nothing in the original.
AParam AMission::SetDiseaseLevel(const AParams&, AParams&)
{
	return true;
}

AParam AMission::DinoHunted(const AParams&, AParams&)
{
	return true;
}

AParam AMission::MakeDinoEscape(const AParams&, AParams&)
{
	return true;
}

AParam AMission::GetEscapedDinoCount(const AParams&, AParams&)
{
	return 0;
}

AParam AMission::IsDisplayingHelpDialog(const AParams&, AParams&)
{
	return (m_uiFlags & FLAG_DIALOG_OPEN) != 0;
}

// The settings of the mission; a saved game already has them.
AParam AMission::SysInternalInfoFn(const AParams& arguments, AParams&)
{
	if (m_bHasResumed)
		return true;
	const AParam& value = arguments.GetParam(1);
	switch (arguments.GetParam(0).GetInt32())
	{
	case MISSION_INFO_BUDGET:
		AParkManager::GetPlayerInfo()->SetInitialMoney(value.GetInt32());
		AParkManager::GetParkInfo()->GetHeadOfficePerformanceData()->Clear();
		break;
	case MISSION_INFO_SAVE_STATE:
	{
		ASaveData data(true);
		if (data.Open(ASaveData::sm_szDefaultMissionDirectory, value.GetString(), Toshi::TWString()))
			data.Deserialise();
		break;
	}
	case MISSION_INFO_OBJECTIVES:
		AMissionController::GetInstance()->SetObjectiveCount(value.GetInt32());
		break;
	case MISSION_INFO_GIVE_RESEARCH:
		if (value.GetInt32() != 0)
			AParkManager::GetResearchManager()->CheatGiveAllResearch();
		break;
	default:
		break;
	}
	return true;
}

AParam AMission::SysInternalSystemActiveFn(const AParams& arguments, AParams&)
{
	const auto systems = static_cast<unsigned int>(arguments.GetParam(0).GetInt32());
	if (arguments.GetParam(1).GetBool())
		jpog::EnableGameSystems(systems);
	else
		jpog::DisableGameSystems(systems);
	return true;
}

AParam AMission::SysInternalGetParamVarFn(const AParams& arguments, AParams& variables)
{
	return variables.GetParam(arguments.GetParam(0).GetInt32());
}

AParam AMission::SysInternalGetParamOneFn(const AParams& arguments, AParams&)
{
	return arguments.GetParam(0);
}

AParam AMission::SysInternalFeatureDisableFn(const AParams& arguments, AParams&)
{
	jpog::GetFeatureInfo().SetFeatureAllowed(GetPooled(arguments.GetParam(0)), false);
	return true;
}

AParam AMission::SysInternalFeatureEnableFn(const AParams& arguments, AParams&)
{
	const TPCString name = GetPooled(arguments.GetParam(0));
	jpog::GetFeatureInfo().SetFeatureAllowed(name, true);
	jpog::GetFeatureInfo().SetFeatureAvailable(name, true);
	return true;
}

AParam AMission::SysInternalResearchDisableFn(const AParams& arguments, AParams&)
{
	jpog::GetFeatureInfo().SetFeatureAllowed(GetPooled(arguments.GetParam(0)), false);
	return true;
}

AParam AMission::SysInternalMailDisableFn(const AParams& arguments, AParams&)
{
	jpog::GetFeatureInfo().SetFeatureAllowed(GetPooled(arguments.GetParam(0)), false);
	return true;
}

AParam AMission::SysInternalFossilsEnableFn(const AParams& arguments, AParams&)
{
	AFossilHuntManager& manager = *AParkManager::GetFossilHuntManager();
	AFossilHuntGround* ground = manager.FindHuntingGround(GetPooled(arguments.GetParam(0)));
	if (ground && !m_bHasResumed)
	{
		ground->UnlockGround();
		if (AFossilHuntGroundSet* set = manager.FindHuntingGroundSetForGround(ground))
			set->UserChosen(ground);
	}
	return true;
}

AParam AMission::SysInternalSpawnMission(const AParams& arguments, AParams&)
{
	AMissionController::GetInstance()->AddSubMission(arguments.GetParam(0).GetString().GetString(0));
	return true;
}

AParam AMission::SysInternalObjParamFn(const AParams& arguments, AParams& variables)
{
	SetObjectiveParameters(arguments, variables);
	return true;
}

AParam AMission::SysInternalMisParamFn(const AParams& arguments, AParams& variables)
{
	SetMissionParameters(arguments, variables);
	return true;
}
