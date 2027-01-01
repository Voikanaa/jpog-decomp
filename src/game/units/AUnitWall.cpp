#include "game/units/AUnitWall.h"

#include "game/ADefaultState.h"
#include "game/ALocale.h"
#include "game/AParkManager.h"
#include "game/AParticleSystem.h"
#include "game/APlayerInfo.h"
#include "game/AResearchItem.h"
#include "game/AResearchManager.h"
#include "game/ARootStateController.h"
#include "game/ASoundManager.h"
#include "game/AStationarySteer.h"
#include "game/AUnitFactoryUnitType.h"
#include "game/AUnitOrders.h"
#include "game/AUnitSelection.h"
#include "game/AUnitTraits.h"
#include "game/AWallLayingState.h"
#include "game/AWallUnitNode.h"
#include "game/ParkState.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TLString;
using Toshi::TObject;
using Toshi::TSystem;
using Toshi::TVector3;

namespace
{

constexpr unsigned int VAR_HEALTH = 11;
constexpr const char* SECTION_TRAITS = "Traits";

enum Text
{
	TEXT_FENCE_INTACT = 0x1403,
	TEXT_WEAKEST_SECTION = 0x1406,
	TEXT_NO_MONEY_TO_REPAIR = 0x1407,
	TEXT_NO_MONEY_TO_UPGRADE = 0x1408,
	TEXT_UPGRADE_HEADING = 0x205C,
	TEXT_UPGRADE_COST = 0x205D,
	TEXT_REPAIR_HEADING = 0x205E,
	TEXT_REPAIR_COST = 0x205F,
	TEXT_GAP_HEADING = 0x2060,
	TEXT_GAP = 0x2061
};

TLString GetText(int id)
{
	return TSystem::GetLocale()->Get(id);
}

void ShowHint(const TLString& text)
{
	jpog::GetRootStateController().GetCurrentGameState().GetHUDState().SetHintMessage(text, 0.0f);
}

void PlayNoMoneySounds()
{
	constexpr int SOUND_BLOCKED = 0xB;
	constexpr int SOUND_NO_MONEY = 0x21E; // our name
	ASoundManager::GetInstance()->PlaySound(SOUND_BLOCKED);
	ASoundManager::GetInstance()->PlaySound(SOUND_NO_MONEY);
}

AMessagePopupState* CreateQuestion(int heading, const TLString& message, bool closes)
{
	return new AMessagePopupState(GetText(heading), message, closes, AGUICommands::COMMAND_YES,
	                              AGUICommands::COMMAND_NO, AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE,
	                              false, 60.0f);
}

bool IsResearched(const char* name)
{
	const AResearchItem* item =
	    AParkManager::GetResearchManager()->FindItemByName(TSystem::GetCStringPool()->Get(name));
	return item && item->GetStatus() == AResearchManager::RESEARCH_DONE;
}

} // namespace

namespace jpog
{

JPOG_DEFINE_CLASS(AUnitWall, AUnit)

AUnitOrders* AUnitWall::ms_poOrders;
Toshi::TListener<AUnitWall, AMessagePopupState, AMessagePopupState::ResponseEvent> AUnitWall::ms_oPopupListener;

AUnitWall::~AUnitWall()
{
	delete m_pSteer;
	m_pSteer = nullptr;
}

bool AUnitWall::OnCreate()
{
	m_pSteer = new AStationarySteer;
	m_pSteer->Create(TVector3::VEC_ZERO, *this, GetSimLOD());
	m_pTypeInfo->GetUnitAttribute(m_fHealth, AUnitTraits::GetTraitString(TRAIT_HEALTH), SECTION_TRAITS);
	return AUnit::OnCreate();
}

bool AUnitWall::LoadUnitVariables()
{
	AUnit::LoadUnitVariables();
	return true;
}

float AUnitWall::GetTrait(unsigned int index) const
{
	float value = 0.0f;
	m_pTypeInfo->GetUnitAttribute(value, AUnitTraits::GetTraitString(index), SECTION_TRAITS);
	return value;
}

AWallManager::WALLSIZE AUnitWall::GetSize() const
{
	switch (static_cast<const char*>(m_pTypeInfo->GetName())[2])
	{
	case '1':
		return AWallManager::WALLSIZE_SMALL;
	case '2':
		return AWallManager::WALLSIZE_MEDIUM;
	default:
		return AWallManager::WALLSIZE_LARGE;
	}
}

bool AUnitWall::MoveTo(const TVector3& position)
{
	return static_cast<AStationarySteer*>(m_pSteer)->Imp_SetPosition(position);
}

void AUnitWall::BreakWall(const TVector3& position, const TVector3& direction)
{
	constexpr float BLAST_RADIUS = 16.0f;
	if (m_bIsBroken)
		return;
	m_bIsBroken = true;
	GetParticleSystem()->CreateDebris(m_pSteer->GetPosition(), direction, m_pSteer->GetFacingDir(),
	                                  static_cast<AParticleSystem::DEBRIS>(GetSize()), position, BLAST_RADIUS);
	SetVar(VAR_HEALTH, 0.0f);
	AWallManager* walls = AParkManager::GetWallManager();
	walls->DestroyWall(walls->GetWall(this), true, true);
}

// The orders

AUnitOrders* AUnitWall::GetOrders()
{
	if (ms_poOrders)
		return ms_poOrders;
	ms_poOrders = new AUnitOrders(*AUnit::StaticGetOrders());
	const auto add =
	    [](int type, const char* name, int label, bool (AUnitWall::*isAllowed)(), bool (AUnitWall::*execute)())
	{
		AUnitOrder::Hack functions = {static_cast<AUnitOrder::Hack::Function>(isAllowed),
		                              static_cast<AUnitOrder::Hack::Function>(execute)};
		ms_poOrders->AddOrder(static_cast<AUnitOrder::Type>(type), TSystem::GetCStringPool()->Get(name), GetText(label),
		                      GetText(label + 1), functions);
	};
	add(0x20, "Order_TestFence", 0x2C10, &AUnitWall::IsOrderAllowed_TestFence, &AUnitWall::ExecuteOrder_TestFence);
	add(0x22, "Order_Maintenance", 0x2C06, &AUnitWall::IsOrderAllowed_Maintenance,
	    &AUnitWall::ExecuteOrder_Maintenance);
	add(0x23, "Order_Upgrade", 0x2C14, &AUnitWall::IsOrderAllowed_Upgrade, &AUnitWall::ExecuteOrder_Upgrade);
	return ms_poOrders;
}

AWallUnitNode* AUnitWall::GetPostAhead()
{
	constexpr float HALF_LENGTH = 4.0f;
	const auto getOffset = [](float direction)
	{
		return direction > 0.5f ? HALF_LENGTH : direction < -0.5f ? -HALF_LENGTH : 0.0f;
	};
	const TVector3 position = m_pSteer->GetPosition();
	const TVector3 facing = m_pSteer->GetFacingDir();
	return AParkManager::GetWallManager()->GetPost(static_cast<int>(position.x + getOffset(facing.x)),
	                                               static_cast<int>(position.z + getOffset(facing.z)));
}

AWallUnitNode* AUnitWall::GetPost()
{
	if (static_cast<const char*>(m_pTypeInfo->GetName())[0] == 'w')
		return GetPostAhead();
	const TVector3 position = m_pSteer->GetPosition();
	return AParkManager::GetWallManager()->GetPost(static_cast<int>(position.x), static_cast<int>(position.z));
}

bool AUnitWall::IsOrderAllowed_TestFence()
{
	return m_fHealth > 0.0f;
}

bool AUnitWall::ExecuteOrder_TestFence()
{
	constexpr int MAX_DISTANCE = 10;
	constexpr float HEALTH_OF_POSTS = 0.132f;

	AWallManager* walls = AParkManager::GetWallManager();
	AWallUnitNode* post;
	if (static_cast<const char*>(m_pTypeInfo->GetName())[0] == 'w')
	{
		post = GetPostAhead();
	}
	else
	{
		const TVector3 position = m_pSteer->GetPosition();
		post = walls->GetClosestPost(static_cast<int>(position.x), static_cast<int>(position.z), MAX_DISTANCE, false,
		                             false);
	}
	if (!post)
		return false;

	float fullHealth = 0.0f; // the original leaves it undefined
	m_pTypeInfo->GetUnitAttribute(fullHealth, AUnitTraits::GetTraitString(TRAIT_HEALTH), SECTION_TRAITS);
	AWallUnitNode* weakest = walls->FindWeakestWall(post, true);
	if (!weakest)
		return false;
	const WALLTYPE type = weakest->GetType();
	if (type == WALLTYPE_POST || type == WALLTYPE_COUNT_PER_SIZE + WALLTYPE_POST ||
	    type == 2 * WALLTYPE_COUNT_PER_SIZE + WALLTYPE_POST)
		fullHealth = HEALTH_OF_POSTS;
	if (weakest->GetHealth() == fullHealth)
	{
		ShowHint(GetText(TEXT_FENCE_INTACT));
		return true;
	}
	AParkManager::GetUnitSelection()->SetSelectedUnit(weakest->GetWallUnit());
	ShowHint(GetText(TEXT_WEAKEST_SECTION));
	return true;
}

bool AUnitWall::IsOrderAllowed_Maintenance()
{
	float fullHealth;
	return m_pTypeInfo->GetUnitAttribute(fullHealth, AUnitTraits::GetTraitString(TRAIT_HEALTH), SECTION_TRAITS) &&
	       m_fHealth < fullHealth;
}

bool AUnitWall::ExecuteOrder_Maintenance()
{
	AWallManager* walls = AParkManager::GetWallManager();
	if (AWallUnitNode* wall = walls->GetWall(this))
	{
		const int cost = walls->GetMaintenenceCost(wall);
		if (cost > AParkManager::GetPlayerInfo()->GetPlayerMoney())
		{
			ShowHint(GetText(TEXT_NO_MONEY_TO_REPAIR));
			PlayNoMoneySounds();
			return true;
		}
		AMessagePopupState* popup =
		    CreateQuestion(TEXT_REPAIR_HEADING, ALocale::FormatTags(TEXT_REPAIR_COST, PPropertyValue(cost)), false);
		ms_oPopupListener.Connect(&popup->GetResponseEmitter(), this, &AUnitWall::OnMaintenanceResponse, 0);
		GetRootStateController().GetCurrentGameState().TransferControl(popup);
		return true;
	}

	// A post of which a section is missing
	const TVector3 position = m_pSteer->GetPosition();
	if (!walls->GetPost(static_cast<int>(position.x), static_cast<int>(position.z)))
		return false;
	auto* popup = new AMessagePopupState(GetText(TEXT_GAP_HEADING), GetText(TEXT_GAP), false, AGUICommands::COMMAND_OK,
	                                     AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE,
	                                     AGUICommands::COMMAND_NONE, false, 60.0f);
	ms_oPopupListener.Connect(&popup->GetResponseEmitter(), this, &AUnitWall::OnGapResponse, 0);
	GetRootStateController().GetCurrentGameState().TransferControl(popup);
	return true;
}

bool TSTDCALL AUnitWall::OnMaintenanceResponse(AUnitWall* wall, AMessagePopupState* popup, ResponseEvent* event)
{
	if (event->m_eCommand != AGUICommands::COMMAND_YES)
	{
		popup->RemoveSelf();
		return false;
	}
	AWallManager* walls = AParkManager::GetWallManager();
	AWallUnitNode* node = walls->GetWall(wall);
	if (!node)
		return false;
	AParkManager::GetPlayerInfo()->HaveCost(walls->GetMaintenenceCost(node), APlayerInfo::MONEY_BUILDING);
	walls->PerformMaitenence(node);
	GetRootStateController().GetCurrentGameState().GetHUDState().SetContextCommand(AGUIGameHUD::CONTEXT_BUTTON_4,
	                                                                               AGUICommands::COMMAND_NONE);

	// The repair can replace the unit: selects the one that is there now.
	const TVector3 position = wall->m_pSteer->GetPosition();
	node = walls->GetWall(static_cast<int>(position.x), static_cast<int>(position.z), WALLDIR_POSZ, true);
	if (!node)
		return false;
	AParkManager::GetUnitSelection()->SetSelectedUnit(node->GetWallUnit());
	ADefaultState::ChangeCameraOnActivate(false);
	popup->RemoveSelf();
	ADefaultState::ChangeCameraOnActivate(true);
	ShowHint(TLString());
	return false;
}

bool TSTDCALL AUnitWall::OnGapResponse(AUnitWall* wall, AMessagePopupState* popup, ResponseEvent* event)
{
	AWallUnitNode* post = nullptr;
	if (event->m_eCommand == AGUICommands::COMMAND_OK && wall)
	{
		const TVector3 position = wall->m_pSteer->GetPosition();
		post = AParkManager::GetWallManager()->GetPost(static_cast<int>(position.x), static_cast<int>(position.z));
	}
	if (!post)
	{
		popup->RemoveSelf();
		return false;
	}
	const AWallManager::WALLSIZE size = wall->GetSize();
	AParkManager::GetUnitSelection()->SetSelectedUnit(nullptr);
	ARootState& state = GetRootStateController().GetCurrentGameState();
	post->SetBroken(false);
	state.ReturnToExactState(ADefaultState::m_sClass)->TransferControl(new AWallLayingState(size, post));
	return false;
}

bool AUnitWall::IsOrderAllowed_Upgrade()
{
	const AWallManager::WALLSIZE size = GetSize();
	if (static_cast<const char*>(m_pTypeInfo->GetName())[2] == '3' || !(GetVar(VAR_HEALTH) > 0.0f))
		return false;
	if (size != AWallManager::WALLSIZE_SMALL)
		return IsResearched("FenceType3");
	// Without the medium fences the large ones would do, but only if the research has an item for the medium ones.
	if (!AParkManager::GetResearchManager()->FindItemByName(TSystem::GetCStringPool()->Get("FenceType2")))
		return false;
	return IsResearched("FenceType2") || IsResearched("FenceType3");
}

// Small fences become large if the medium ones haven't been researched.
bool AUnitWall::MustUpgradeToLargest() const
{
	if (GetSize() != AWallManager::WALLSIZE_SMALL)
		return false;
	return AParkManager::GetResearchManager()->FindItemByName(TSystem::GetCStringPool()->Get("FenceType2")) &&
	       !IsResearched("FenceType2");
}

// The original also asks whether the feature "electricfenceupgrade" is allowed, but ignores the answer.
bool AUnitWall::ExecuteOrder_Upgrade()
{
	const int cost = AParkManager::GetWallManager()->GetUpgradeCost(GetPost(), MustUpgradeToLargest());
	if (cost > AParkManager::GetPlayerInfo()->GetPlayerMoney())
	{
		ShowHint(ALocale::FormatTags(TEXT_NO_MONEY_TO_UPGRADE, PPropertyValue(cost)));
		PlayNoMoneySounds();
		return true;
	}
	AMessagePopupState* popup =
	    CreateQuestion(TEXT_UPGRADE_HEADING, ALocale::FormatTags(TEXT_UPGRADE_COST, PPropertyValue(cost)), true);
	ms_oPopupListener.Connect(&popup->GetResponseEmitter(), this, &AUnitWall::OnUpgradeResponse, 0);
	GetRootStateController().GetCurrentGameState().TransferControl(popup);
	return true;
}

bool TSTDCALL AUnitWall::OnUpgradeResponse(AUnitWall* wall, AMessagePopupState*, ResponseEvent* event)
{
	if (event->m_eCommand != AGUICommands::COMMAND_YES)
		return false;
	AWallManager* walls = AParkManager::GetWallManager();
	AWallUnitNode* post = wall->GetPost();
	const bool isToLargest = wall->MustUpgradeToLargest();
	AParkManager::GetPlayerInfo()->HaveCost(walls->GetUpgradeCost(post, isToLargest), APlayerInfo::MONEY_BUILDING);
	walls->UpgradeWall(post, false, true, true, isToLargest);
	if (static_cast<const char*>(wall->m_pTypeInfo->GetName())[2] == '3')
		GetRootStateController().GetCurrentGameState().GetHUDState().SetContextCommand(AGUIGameHUD::CONTEXT_BUTTON_2,
		                                                                               AGUICommands::COMMAND_NONE);
	return false;
}

} // namespace jpog
