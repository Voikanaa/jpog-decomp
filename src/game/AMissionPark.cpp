#include "game/ACamera.h"
#include "game/ACameraManager.h"
#include "game/ACleanerControllerList.h"
#include "game/ACorporateInfo.h"
#include "game/ADNAItem.h"
#include "game/ADNAManager.h"
#include "game/ADinoInfo.h"
#include "game/ADinoList.h"
#include "game/AFeatureInfo.h"
#include "game/AFollowCamera.h"
#include "game/AFollowState.h"
#include "game/AFossilHuntDialog.h"
#include "game/AFossilHuntGround.h"
#include "game/AFossilHuntManager.h"
#include "game/AHQualities.h"
#include "game/AHeadOfficeDialogState.h"
#include "game/ALostControllerState.h"
#include "game/AMission.h"
#include "game/AModalDialogState.h"
#include "game/AMusicManager.h"
#include "game/AParkEventSystem.h"
#include "game/AParkInfo.h"
#include "game/AParkManager.h"
#include "game/AParkStatistics.h"
#include "game/AParkTime.h"
#include "game/APlayerInfo.h"
#include "game/AResearchItem.h"
#include "game/AResearchManager.h"
#include "game/ARootStateController.h"
#include "game/AUnitBuilding.h"
#include "game/AUnitDialog.h"
#include "game/AUnitDinosaur.h"
#include "game/AUnitInfoState.h"
#include "game/AUnitManager.h"
#include "game/AUnitSelection.h"
#include "game/AVisComponent.h"
#include "game/ParkState.h"
#include "toshi/kernel/TSystem.h"

using Toshi::TPCString;
using Toshi::TSystem;

// The functions of missions for the park, its research and the state of the game.

namespace
{

constexpr auto MUSIC_FOLLOW_DINOSAUR = static_cast<AMusic::MUSICID>(0x16);

TPCString GetPooled(const AParam& name)
{
	return TSystem::GetCStringPool()->Get(name.GetString());
}

const Toshi::TClass* FindClass(const AParam& name)
{
	return Toshi::TClass::Find(name.GetString().GetString(0), nullptr);
}

ARootState& GetCurrentState()
{
	return jpog::GetRootStateController().GetCurrentGameState();
}

const TPCString& GetSpeciesName(int index)
{
	return AParkManager::GetDNAManager()->GetDinoList()->GetDinoInfo(index)->GetTypeName();
}

} // namespace

AParam AMission::GetCurrentProfit(const AParams&, AParams&)
{
	return static_cast<int>(
	    AParkManager::GetParkStats()->GetStatistic(AParkStatistics::STATISTIC_TOTAL_PROFIT).GetTotal());
}

// How good the best building of a type is: one of its qualities, or the sum of the first three.
AParam AMission::GetExperienceRating(const AParams& arguments, AParams&)
{
	const TPCString type = GetPooled(arguments.GetParam(0));
	float best = 0.0f;
	Toshi::TNodeList<AUnit>& units = AUnitManager::GetUnitManager()->GetUnitList();
	for (AUnit* unit = units.Begin(); unit != units.End(); unit = unit->Next())
	{
		if (unit->IsDying() || !unit->IsBuilding() || type != unit->GetTypeInfo()->GetTypeName())
			continue;
		const auto* component =
		    static_cast<const AVisComponent*>(static_cast<AVisibleUnit*>(unit)->GetComponent(AVisComponent::m_sClass));
		const AHQualities* qualities = component ? component->GetDinoHabitatQualities() : nullptr;
		if (!qualities) // the original only checks it for one quality
			continue;
		float rating;
		if (arguments.NumParams() > 1)
			rating = qualities->GetValueCapped(arguments.GetParam(1).GetInt32());
		else
			rating = qualities->GetValueCapped(0) + qualities->GetValueCapped(1) + qualities->GetValueCapped(2);
		if (rating > best)
			best = rating;
	}
	return best;
}

// The variables: the species that the player has looked at, those that are wanted, and the number of the last
// dinosaur. Gives 1 for a new species, 2 for another dinosaur of a known one, else 0.
AParam AMission::UnitQueried(const AParams& arguments, AParams& variables)
{
	AUnit* unit = AParkManager::GetUnitSelection()->GetSelectedUnit();
	const int lastIndex = arguments.GetParam(2).GetInt32();
	if (unit && jpog::GetCameraManager()->GetActiveCamera()->IsA(AFollowCamera::m_sClass))
	{
		const int seen = jpog::MissionHelpers::GetVarInt(arguments, 0, variables);
		const int wanted = jpog::MissionHelpers::GetVarInt(arguments, 1, variables);
		const int id = static_cast<int>(unit->GetUID());
		const ADinoList& species = *AParkManager::GetDNAManager()->GetDinoList();
		for (int i = 0; i < species.GetNumDinoTypes(); ++i)
		{
			const int bit = 1 << (i & 31);
			if (species.GetDinoInfo(i)->GetUnitTypeInfo() != unit->GetTypeInfo())
				continue;
			if (seen & bit)
			{
				if (jpog::MissionHelpers::GetVarInt(arguments, 2, variables) == id)
					return 0;
				variables.SetParam(lastIndex, id);
				return 2;
			}
			if (wanted & bit)
			{
				variables.SetParam(arguments.GetParam(0).GetInt32(), seen | bit);
				variables.SetParam(lastIndex, id);
				return 1;
			}
		}
	}
	variables.SetParam(lastIndex, -1);
	return 0;
}

AParam AMission::GetCurrentFunds(const AParams&, AParams&)
{
	return AParkManager::GetPlayerInfo()->GetPlayerMoney();
}

AParam AMission::SetEmergencyMode(const AParams& arguments, AParams&)
{
	AParkManager& park = *AParkManager::GetParkManager();
	if (arguments.GetParam(0).GetBool())
	{
		park.SetParkState(AParkManager::PARK_EMERGENCY);
		park.StopParkEmergencySiren();
	}
	else
	{
		park.SetParkState(AParkManager::PARK_OPEN);
	}
	return true;
}

// 0 asks whether it is open, 1 whether there is an emergency.
AParam AMission::GetParkMode(const AParams& arguments, AParams&)
{
	const int mode = arguments.GetParam(0).GetInt32();
	const AParkManager::ParkState state = AParkManager::GetParkManager()->GetParkState();
	return (mode == 0 && state == AParkManager::PARK_OPEN) || (mode == 1 && state == AParkManager::PARK_EMERGENCY);
}

AParam AMission::SetParkOpen(const AParams& arguments, AParams&)
{
	return AParkManager::GetParkManager()->SetParkState(arguments.GetParam(0).GetBool() ? AParkManager::PARK_OPEN
	                                                                                    : AParkManager::PARK_CLOSING);
}

AParam AMission::OpenPark(const AParams& arguments, AParams&)
{
	const bool isOpen = arguments.NumParams() == 0 || arguments.GetParam(0).GetBool();
	AParkManager::GetParkManager()->SetParkState(isOpen ? AParkManager::PARK_OPEN : AParkManager::PARK_STATE_3);
	return true;
}

// In seconds, or days, weeks, months or years of the game.
AParam AMission::GetElapsedTime(const AParams& arguments, AParams&)
{
	const AParkTime& time = *AParkManager::GetParkTime();
	switch (arguments.GetParam(0).GetInt32())
	{
	case 0:
		return time.GetTotalParkTime();
	case 1:
		return time.GetTotalGameDays();
	case 2:
		return time.GetTotalGameWeeks();
	case 3:
		return time.GetTotalGameMonths();
	case 4:
		return time.GetTotalGameYears();
	default:
		return 0.0f;
	}
}

AParam AMission::SetCPHIL(const AParams& arguments, AParams&)
{
	AParkManager::GetCorporateInfo()->ForceSetCphil(arguments.GetParam(0).GetFloat());
	return true;
}

// 0 and a species: the camera follows a dinosaur of it, or the last one if there is none.
AParam AMission::SetGameState(const AParams& arguments, AParams&)
{
	if (arguments.GetParam(0).GetInt32() != 0)
		return true;
	const TPCString type = GetPooled(arguments.GetParam(1));
	Toshi::TManagedPtr<AUnitProxy> chosen;
	Toshi::TNodeList<AUnitProxyNode>& nodes =
	    AUnitManager::GetUnitManager()->GetTypeLookupList(AUnitManager::LIST_DINOSAURS);
	for (AUnitProxyNode* node = nodes.Begin(); node != nodes.End(); node = node->Next())
	{
		chosen = node->m_pUnit;
		const AUnit* unit = chosen ? chosen->GetUnit() : nullptr;
		if (unit && static_cast<const AUnitDinosaur*>(unit)->GetDinoInfo()->GetTypeName() == type)
			break;
	}
	jpog::GetRootStateController().TransferControl(new AFollowState(chosen));
	AMusicManager::GetInstance()->PlayTrack(MUSIC_FOLLOW_DINOSAUR, 0, AMusicManager::s_cfFadeLength, true);
	return true;
}

// The class of the state, and for one with a dialog the class of that.
AParam AMission::IsCurrentGameState(const AParams& arguments, AParams&)
{
	ARootState& state = GetCurrentState();
	const Toshi::TClass* stateClass = FindClass(arguments.GetParam(0));
	if (!stateClass || !state.IsExactly(*stateClass))
		return false;
	if (arguments.NumParams() < 2)
		return true;
	const Toshi::TObject* dialog = nullptr;
	if (state.IsA(AModalDialogState::m_sClass))
		dialog = jpog::GetDialog(static_cast<AModalDialogState&>(state));
	else if (state.IsA(AUnitInfoState::m_sClass))
		dialog = static_cast<AUnitInfoState&>(state).GetActiveDialog();
	const Toshi::TClass* dialogClass = FindClass(arguments.GetParam(1));
	return dialog && dialogClass && dialog->IsA(*dialogClass);
}

// A lost controller doesn't count: the state below it does.
AParam AMission::NotCurrentGameState(const AParams& arguments, AParams&)
{
	const ARootState* state = &GetCurrentState();
	if (state->IsExactly(ALostControllerState::m_sClass))
		state = state->GetParent();
	const Toshi::TClass* stateClass = FindClass(arguments.GetParam(0));
	return !state || !stateClass || !state->IsExactly(*stateClass);
}

AParam AMission::SetFeatureAllowed(const AParams& arguments, AParams&)
{
	jpog::GetFeatureInfo().SetFeatureAllowed(GetPooled(arguments.GetParam(0)), true);
	return true;
}

AParam AMission::IsFeatureAvailable(const AParams& arguments, AParams&)
{
	return jpog::GetFeatureInfo().IsFeatureAvailable(GetPooled(arguments.GetParam(0)));
}

// In stars.
AParam AMission::GetParkRating(const AParams&, AParams&)
{
	return static_cast<float>(AParkManager::GetParkInfo()->GetCurrent10Rating()) * 0.5f;
}

AParam AMission::GetCleanerCount(const AParams&, AParams&)
{
	return AParkManager::GetParkManager()->GetCleanerControllerList()->GetTotalNumStaff();
}

// Whether the park extracts the DNA of a species now.
AParam AMission::IsCurrentSequence(const AParams& arguments, AParams&)
{
	const ADNAItem* item = AParkManager::GetDNAManager()->GetSequenceItem();
	return item && GetSpeciesName(item->GetDinoIndex()) == GetPooled(arguments.GetParam(0));
}

AParam AMission::IsCurrentResearch(const AParams& arguments, AParams&)
{
	const AResearchItem* item = AParkManager::GetResearchManager()->GetCurrentResearch();
	return item && item->GetName() == GetPooled(arguments.GetParam(0));
}

AParam AMission::GetAllocatedFossilTeams(const AParams& arguments, AParams&)
{
	const AFossilHuntGround* ground =
	    AParkManager::GetFossilHuntManager()->FindHuntingGround(GetPooled(arguments.GetParam(0)));
	return ground ? ground->GetTotalAllocatedTeams() : 0;
}

AParam AMission::RemoveAllMailMessages(const AParams&, AParams&)
{
	AParkManager::GetParkEventSystem()->RemoveAllEvents();
	return true;
}

AParam AMission::ShowObjectives(const AParams&, AParams&)
{
	GetCurrentState().TransferControl(new AHeadOfficeDialogState("AHeadOfficeObjectivesDialog"));
	return true;
}

AParam AMission::ObjectivesClosed(const AParams&, AParams&)
{
	return !GetCurrentState().IsA(AHeadOfficeDialogState::m_sClass);
}

// Whether the player looks at a fossil ground in the dialog.
AParam AMission::IsCurrentHunt(const AParams& arguments, AParams&)
{
	const AFossilHuntGround* ground = AFossilHuntDialog::sm_pCurrentGround;
	return ground && ground->GetName() == GetPooled(arguments.GetParam(0));
}

// Whether the park has fossils of a species in store.
AParam AMission::FossilsFound(const AParams& arguments, AParams&)
{
	const TPCString type = GetPooled(arguments.GetParam(0));
	Toshi::TNodeList<ADNAItem>& items = AParkManager::GetDNAManager()->GetItemsStored();
	for (const ADNAItem* item = items.Begin(); item != items.End(); item = item->Next())
	{
		if (item->GetType() == ADinoConstants::ITEM_TYPE_FOSSIL && GetSpeciesName(item->GetDinoIndex()) == type)
			return true;
	}
	return false;
}

AParam AMission::AccumulateStatistic(const AParams& arguments, AParams&)
{
	AParkManager::GetParkStats()->AccumulateStatistic(
	    static_cast<AParkStatistics::StatisticType>(arguments.GetParam(0).GetInt32()),
	    arguments.GetParam(1).GetFloat());
	return true;
}

AParam AMission::SetStatistic(const AParams& arguments, AParams&)
{
	const auto type = static_cast<AParkStatistics::StatisticType>(arguments.GetParam(0).GetInt32());
	const float value = arguments.GetParam(1).GetFloat();
	AParkManager::GetParkStats()->SetStatistic(type, value);
	if (type == AParkStatistics::STATISTIC_VISITOR_AVERAGE_SEC)
		AParkManager::GetParkInfo()->SetAverageSec(value);
	return true;
}
