#include "game/AFossilHuntDialog.h"

#include "game/AConstants.h"
#include "game/ADNAManager.h"
#include "game/ADinopediaState.h"
#include "game/ADinopediaTextDialogs.h"
#include "game/AFossilHuntDigSite.h"
#include "game/AFossilHuntGround.h"
#include "game/AFossilHuntGroundMap.h"
#include "game/AFossilHuntGroundSet.h"
#include "game/AFossilHuntManager.h"
#include "game/AFossilHuntWorldMap.h"
#include "game/AGUIInputContext.h"
#include "game/ALocale.h"
#include "game/AMissionController.h"
#include "game/AParkEventSystem.h"
#include "game/AParkManager.h"
#include "game/APlayerInfo.h"
#include "game/ARootStateController.h"
#include "game/ASoundManager.h"
#include "game/DNAItemPanel.h"
#include "game/ParkState.h"
#include "game/WidgetText.h"
#include "pguicore/PGUISliderBar.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/gui/TGUITextureSection.h"
#include "toshi/gui/TGUIWidgetAction.h"
#include "toshi/kernel/math/TMath.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TLString;
using Toshi::TObject;
using Toshi::TSystem;

JPOG_DEFINE_CLASS(AFossilHuntDialog, AFullScreenDialog)

AFossilHuntGround* AFossilHuntDialog::sm_pCurrentGround = nullptr;

namespace
{

constexpr int LIBRARY_GAME = 2; // "gui_ingame"
constexpr int LIBRARY_FOSSIL_HUNT = 3;

constexpr int SOUND_ZOOM_OUT = 2;
constexpr int SOUND_ZOOM_IN = 6;
constexpr int SOUND_AMBIENT = 8;
constexpr int SOUND_NOT_POSSIBLE = 0x0B;

constexpr int EVENT_OPENED = 0x91;
constexpr float QUESTION_TIME = 60.0f; // unused, as it isn't timed

// The labels of the action that zooms in.
constexpr int LABEL_ENTER = 0x2835;
constexpr int LABEL_CHOOSE = 0x2838; // on Site B
constexpr int LABEL_UNLOCK = 0x2839;

constexpr int TITLE_QUESTION = 0x380A;
constexpr int TITLE_NOT_POSSIBLE = 0x380B;
constexpr int TITLE_NO_MONEY = 0x380C;
constexpr int TEXT_UNLOCK = 0x380D;
constexpr int TEXT_UNLOCK_NO_MONEY = 0x380E;
constexpr int TEXT_UNLOCK_PARK_CLOSED = 0x380F;
constexpr int TEXT_CHOOSE = 0x3810;
constexpr int TEXT_CHOOSE_SITE_B = 0x3811;
constexpr int TEXT_LOCKED = 0x3812; // until the park is better
constexpr int TEXT_BUY_TEAM = 0x3813;
constexpr int TEXT_BUY_TEAM_PARK_CLOSED = 0x3814;
constexpr int TEXT_ALL_TEAMS = 0x3815;
constexpr int TEXT_BUY_TEAM_NO_MONEY = 0x3816;
constexpr int HINT_GROUND = 0x3818;
constexpr int HINT_WORLD = 0x3819;
constexpr int HINT_CAN_CHOOSE = 0x381A;
constexpr int HINT_SITE_B = 0x381B;
constexpr int HINT_SITE_B_COMPLETE = 0x381C;

constexpr int DOODAD_CLOSE = 0x10009;
constexpr int DOODAD_SECOND = 0x1000A;
constexpr int DOODAD_FIRST = 0x1000B;
constexpr int DOODAD_POINTER_LEFT = 0x30001;
constexpr int DOODAD_POINTER_RIGHT = 0x30002;

AFossilHuntManager& GetManager()
{
	return *AParkManager::GetFossilHuntManager();
}

ARootState& GetState()
{
	return jpog::GetRootStateController().GetCurrentGameState();
}

bool IsSiteB()
{
	return AMissionController::GetInstance()->IsMissionSiteB(-1);
}

bool IsParkClosed()
{
	return AParkManager::GetParkManager()->GetParkState() == AParkManager::PARK_CLOSED;
}

int GetMoney()
{
	return AParkManager::GetPlayerInfo()->GetPlayerMoney();
}

TLString GetText(int id)
{
	return TSystem::GetLocale()->Get(id);
}

bool IsVisible(const TGUIWidget& widget)
{
	return widget.IsState(TGUIWidget::STATE_VISIBLE);
}

void SetVisible(std::initializer_list<TGUIWidget*> widgets, bool isVisible)
{
	for (TGUIWidget* widget : widgets)
		widget->SetState(TGUIWidget::STATE_VISIBLE, isVisible);
}

void SetHint(int textID)
{
	GetState().GetHUDState().SetHintMessage(GetText(textID), 0.0f);
}

using ResponseListener = Toshi::TListener<AFossilHuntDialog, AMessagePopupState, AMessagePopupState::ResponseEvent>;

// Shows a pop-up with "Yes" and "No", or with "OK". Without a callback nobody hears of the answer.
void AskOrTell(const TLString& title, const TLString& message, bool isQuestion, ResponseListener& listener,
               AFossilHuntDialog* dialog, ResponseListener::TypedCallback callback)
{
	auto* popup =
	    new AMessagePopupState(title, message, true, isQuestion ? AGUICommands::COMMAND_YES : AGUICommands::COMMAND_OK,
	                           isQuestion ? AGUICommands::COMMAND_NO : AGUICommands::COMMAND_NONE,
	                           AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE, false, QUESTION_TIME);
	if (callback != nullptr)
		listener.Connect(&popup->GetResponseEmitter(), dialog, callback, 0);
	GetState().TransferControl(popup);
}

} // namespace

AFossilHuntDialog::AFossilHuntDialog() : AFullScreenDialog("AFossilHuntDialog")
{
	SetBackgroundPicture("Data/Matlibs/bkg_fossilhunt.tml");
	TGUIWidget* panel = m_pGUIDialog->FindNamedChild("MapPanel");
	m_pWorldMap = new AFossilHuntWorldMap();
	m_pWorldMap->SetRegionList(GetManager().GetHuntGroundList());
	m_pWorldMap->SetState(TGUIWidget::STATE_VISIBLE, false);
	m_pWorldMap->SetPosition(m_pWorldMap->GetXOffset(), m_pWorldMap->GetYOffset());
	panel->AddWidget(m_pWorldMap, false);
	m_pGroundMap = new AFossilHuntGroundMap();
	m_pGroundMap->SetState(TGUIWidget::STATE_VISIBLE, false);
	m_pGroundMap->SetPosition(m_pGroundMap->GetXOffset(), m_pGroundMap->GetYOffset());
	panel->AddWidget(m_pGroundMap, false);

	using Commands = AGUICommands;
	AGUIInputContext::AddWidgetAction(m_pWorldMap, DOODAD_POINTER_LEFT, Commands::COMMAND_FSL_HUNT_ZOOM_IN);
	AGUIInputContext::AddWidgetAction(m_pGroundMap, DOODAD_POINTER_LEFT, Commands::COMMAND_FSL_HUNT_ADD_TEAM);
	AGUIInputContext::AddWidgetAction(m_pGroundMap, DOODAD_POINTER_RIGHT, Commands::COMMAND_FSL_HUNT_REMOVE_TEAM);
	jpog::ListenToPushButton(m_oBuyTeamListener, *m_pGUIDialog, "ButtonBuyTeam", this, OnButtonBuyTeamAction);
	m_pBuyTeamButton = m_pGUIDialog->FindNamedChild("ButtonBuyTeam");
	m_pZoomAction = AGUIInputContext::AddWidgetAction(m_pWorldMap, DOODAD_FIRST, Commands::COMMAND_FSL_HUNT_ZOOM_IN);
	AGUIInputContext::AddWidgetAction(m_pGroundMap, DOODAD_CLOSE, Commands::COMMAND_FSL_HUNT_ZOOM_OUT);
	AGUIInputContext::AddWidgetAction(m_pWorldMap, DOODAD_SECOND, Commands::COMMAND_INFO);
	AGUIInputContext::AddWidgetAction(m_pGroundMap, DOODAD_CLOSE, Commands::COMMAND_BACK);

	m_pTeamsPanel = m_pGUIDialog->FindNamedChild("TeamsPanel");
	m_pTeamsBar = static_cast<PGUISliderBar*>(m_pGUIDialog->FindNamedChild("TeamsBar"));
	m_pUnlockedLabel = m_pGUIDialog->FindNamedChild("UnlockedSitesLabel");
	m_pUnlocked = m_pGUIDialog->FindNamedChild("UnlockedSites");
	m_pLocation = m_pGUIDialog->FindNamedChild("Location");
	m_pQuality = m_pGUIDialog->FindNamedChild("Quality");
	m_pProgress = static_cast<PGUISliderBar*>(m_pGUIDialog->FindNamedChild("Progress"));
	m_pPeriod = m_pGUIDialog->FindNamedChild("Period");
	m_pTeams = m_pGUIDialog->FindNamedChild("Teams");
	jpog::GiveText(*m_pTeams);
}

AFossilHuntDialog::~AFossilHuntDialog()
{
	for (TGUIWidget* map : {static_cast<TGUIWidget*>(m_pWorldMap), static_cast<TGUIWidget*>(m_pGroundMap)})
	{
		map->GetParentWidget()->RemoveWidget(map);
		delete map;
	}
	m_pTeams->SetParameter(0, TLString());
	m_pUnlocked->SetParameter(0, TLString());
}

bool AFossilHuntDialog::ProcessCommand(AGUICommands::eSimJPCommandEnum command, TGUIWidget* widget)
{
	switch (command)
	{
	case AGUICommands::COMMAND_FSL_HUNT_ZOOM_IN:
		OnZoomWorldMap();
		return true;
	case AGUICommands::COMMAND_FSL_HUNT_REMOVE_TEAM:
		m_pGroundMap->OnRemoveTeam();
		return true;
	case AGUICommands::COMMAND_FSL_HUNT_BUY_TEAM:
		if (!IsSiteB())
			OnBuyTeam();
		return true;
	case AGUICommands::COMMAND_INFO:
		GetState().TransferControl(
		    new ADinopediaState(&ADinopediaDNADialog::m_sClass, m_pLocation->GetParameter(0).GetTLString()));
		[[fallthrough]]; // an original bug, which only plays a sound: no dig site is selected then
	case AGUICommands::COMMAND_FSL_HUNT_ADD_TEAM:
		m_pGroundMap->OnAddTeam();
		return true;
	case AGUICommands::COMMAND_CANCEL:
	case AGUICommands::COMMAND_BACK:
	case AGUICommands::COMMAND_CLOSE:
	case AGUICommands::COMMAND_ZOOM_OUT:
	case AGUICommands::COMMAND_FSL_HUNT_ZOOM_OUT:
		if (IsVisible(*m_pGroundMap))
		{
			OnZoomGroundMap();
			return true;
		}
		break;
	default:
		break;
	}
	return AGameDialog::ProcessCommand(command, widget);
}

bool AFossilHuntDialog::OnActivate()
{
	ASoundManager::Pause(true);
	jpog::UnloadMaterialLibrary(LIBRARY_GAME);
	jpog::LoadMaterialLibrary(LIBRARY_FOSSIL_HUNT);
	const bool canBuyTeams = !IsSiteB();
	SetVisible({m_pTeamsPanel, m_pBuyTeamButton}, canBuyTeams);
	m_pBuyTeamButton->SetState(TGUIWidget::STATE_ENABLED, canBuyTeams);
	m_pWorldMap->SetOwnerDialog(this);
	m_pGroundMap->SetOwnerDialog(this);
	m_pWorldMap->SetFixedSelectedRegion(false);
	m_pGroundMap->SetFixedSelectedRegion(false);
	m_pWorldMap->SetSelectedRegion(nullptr);
	m_pGroundMap->SetSelectedRegion(nullptr);
	m_pWorldMap->SetRegionList(GetManager().GetHuntGroundList());
	SelectHuntingGround(static_cast<AFossilHuntGround*>(m_pWorldMap->GetSelectedRegion()));
	AParkEventSystem::GetParkEventSystem()->AddEvent(EVENT_OPENED, false, 0, 0.0f);
	const bool result = AFullScreenDialog::OnActivate();
	m_iAmbientSound = ASoundManager::GetInstance()->PlaySound(SOUND_AMBIENT);
	return result;
}

bool AFossilHuntDialog::OnDeactivate()
{
	ASoundManager::GetInstance()->StopSound(m_iAmbientSound);
	m_iAmbientSound = -1;
	ASoundManager::UnPause(true);
	jpog::UnloadMaterialLibrary(LIBRARY_FOSSIL_HUNT);
	jpog::LoadMaterialLibrary(LIBRARY_GAME);
	sm_pCurrentGround = nullptr;
	m_pWorldMap->GetScreen()->ReleasePointer(m_pWorldMap);
	m_pWorldMap->SetOwnerDialog(nullptr);
	m_pGroundMap->SetOwnerDialog(nullptr);
	jpog::SetDialogHint(0);
	return AFullScreenDialog::OnDeactivate();
}

bool AFossilHuntDialog::OnUpdate(float deltaTime)
{
	if (IsVisible(*m_pWorldMap))
		m_pWorldMap->OnUpdate(deltaTime);
	if (IsVisible(*m_pGroundMap))
		m_pGroundMap->OnUpdate(deltaTime);
	return AGameDialog::OnUpdate(deltaTime);
}

AFossilHuntGround* AFossilHuntDialog::GetCurrentGround()
{
	return sm_pCurrentGround;
}

void AFossilHuntDialog::SelectHuntingGround(AFossilHuntGround* ground)
{
	SetVisible({m_pWorldMap}, true);
	SetVisible({m_pGroundMap}, false);
	m_pGUIDialog->SetDefaultFocus(m_pWorldMap);
	m_pWorldMap->SetSelectedRegion(ground);
	m_pWorldMap->RequestFocus();
	m_pGUIDialog->GetScreen()->GetInputContext()->UpdateStatusDisplay();
	SetInfoForHuntingGround(ground);
}

void AFossilHuntDialog::SelectDigSite(AFossilHuntDigSite* site)
{
	SetVisible({m_pGroundMap}, true);
	SetVisible({m_pWorldMap}, false);
	sm_pCurrentGround = site->GetHuntGround();
	m_pGUIDialog->SetDefaultFocus(m_pGroundMap);
	m_pGroundMap->SetHuntGround(site->GetHuntGround());
	m_pGroundMap->SetRegionList(*site->List());
	m_pGroundMap->SetSelectedRegion(site);
	m_pGroundMap->RequestFocus();
	m_pGUIDialog->GetScreen()->GetInputContext()->UpdateStatusDisplay();
	SetHint(HINT_GROUND);
}

void AFossilHuntDialog::OnMapFocusChange(AFossilHuntRegionMap* map)
{
	if (map == m_pWorldMap)
		SetInfoForHuntingGround(static_cast<AFossilHuntGround*>(m_pWorldMap->GetSelectedRegion()));
}

void AFossilHuntDialog::SetInfoForHuntingGround(AFossilHuntGround* ground)
{
	const bool isSiteB = IsSiteB();
	if (ground != nullptr)
	{
		TLString label;
		if (ground->IsUnlocked())
		{
			if (!isSiteB)
				label = GetText(LABEL_ENTER);
		}
		else if (ground->IsEnabled())
			label = GetText(isSiteB ? LABEL_CHOOSE : LABEL_UNLOCK);
		m_pZoomAction->SetLabel(label);
	}
	if (isSiteB)
		SetHint(GetManager().IsAllHuntingGroundSetsUnlocked() ? HINT_SITE_B_COMPLETE : HINT_SITE_B);
	else
		SetHint(GetManager().IsAnyHuntingGroundSetsWaitingForUser() ? HINT_CAN_CHOOSE : HINT_WORLD);
	AGUISystem::GetGUISystem()->GetInputContext()->UpdateStatusDisplay();
}

void AFossilHuntDialog::UpdateFields()
{
	AGameDialog::UpdateFields();
	const int maxTeams = GetManager().GetMaxTeams();
	const auto* icon = static_cast<Toshi::TGUITextureSection*>(m_pTeamsBar->GetParameter(0).GetTObject());
	m_pTeamsBar->SetFixedWidth(icon->GetWidth() * maxTeams);
	m_pTeamsBar->SetRange(0.0f, static_cast<float>(maxTeams));
	m_pTeamsBar->SetCurrentValue(static_cast<float>(maxTeams - GetManager().GetAllocatedTeams()));

	if (IsVisible(*m_pWorldMap))
	{
		SetVisible({m_pProgress, m_pQuality}, false);
		auto* ground = static_cast<AFossilHuntGround*>(m_pWorldMap->GetSelectedRegion());
		SetVisible({m_pLocation, m_pPeriod}, ground != nullptr);
		SetVisible({m_pTeams}, ground != nullptr && !IsSiteB());
		if (ground != nullptr)
		{
			m_pLocation->SetParameter(0, ground->GetTitle());
			m_pPeriod->SetParameter(0, ADinoConstants::GetPeriodName(ground->GetPeriod()));
			jpog::FormatText(*m_pTeams, Toshi::TWString("%d"), ground->GetTotalAllocatedTeams());
		}
		SetVisible({m_pUnlockedLabel, m_pUnlocked}, true);
		m_pUnlocked->SetParameter(0,
		                          ALocale::FormatTags(TSystem::GetLocale()->Get("FieldFormat_NumOutOf"),
		                                              PPropertyValue(GetManager().GetHuntingGroundSetNumUnlocked()),
		                                              PPropertyValue(GetManager().GetHuntingGroundSetMaxUnlocked())));
	}
	else if (IsVisible(*m_pGroundMap))
	{
		const auto* site = static_cast<AFossilHuntDigSite*>(m_pGroundMap->GetSelectedRegion());
		SetVisible({m_pProgress, m_pQuality, m_pLocation, m_pPeriod, m_pTeams}, site != nullptr);
		if (site != nullptr)
		{
			m_pLocation->SetParameter(0, site->GetTitle());
			m_pPeriod->SetParameter(0, ADinoConstants::GetPeriodName(site->GetHuntGround()->GetPeriod()));
			m_pQuality->SetParameter(0, GetManager().GetQualityString(site->GetQuality()));
			m_pProgress->SetCurrentValue(site->GetCurrentProgress());
			jpog::GetOwnText(*m_pTeams).Format(Toshi::TWString("%d / %d").GetString(0), site->GetAllocatedTeams(),
			                                   site->GetMaxTeams());
		}
		SetVisible({m_pUnlockedLabel, m_pUnlocked}, false);
	}
}

bool AFossilHuntDialog::OnZoomWorldMap()
{
	const bool isSiteB = IsSiteB();
	auto* ground = static_cast<AFossilHuntGround*>(m_pWorldMap->GetSelectedRegion());
	if (ground != nullptr && ground->CanEnter())
	{
		if (!isSiteB)
		{
			ASoundManager::GetInstance()->PlaySound(SOUND_ZOOM_IN);
			SelectDigSite(static_cast<AFossilHuntDigSite*>(ground->GetDigSites().Begin()));
		}
		return true;
	}
	if (ground == nullptr || !ground->IsEnabled())
	{
		ASoundManager::GetInstance()->PlaySound(SOUND_NOT_POSSIBLE);
		return true;
	}

	m_pWorldMap->SetFixedSelectedRegion(true);
	TLString title;
	TLString message;
	bool isQuestion = false;
	if (ground->IsLinkedToGroundSet())
	{
		const AFossilHuntGroundSet::Status status = GetManager().FindHuntingGroundSetForGround(ground)->GetStatus();
		if (status == AFossilHuntGroundSet::STATUS_LOCKED)
		{
			title = GetText(TITLE_NOT_POSSIBLE);
			message = GetText(TEXT_LOCKED);
		}
		else if (status == AFossilHuntGroundSet::STATUS_OPEN)
		{
			title = GetText(TITLE_QUESTION);
			message =
			    ALocale::FormatTags(isSiteB ? TEXT_CHOOSE_SITE_B : TEXT_CHOOSE, PPropertyValue(ground->GetTitle()));
			isQuestion = true;
		}
	}
	else if (IsParkClosed())
	{
		title = GetText(TITLE_NOT_POSSIBLE);
		message = GetText(TEXT_UNLOCK_PARK_CLOSED);
	}
	else
	{
		isQuestion = GetMoney() >= ground->GetUnlockCost();
		title = GetText(isQuestion ? TITLE_QUESTION : TITLE_NO_MONEY);
		message = ALocale::FormatTags(isQuestion ? TEXT_UNLOCK : TEXT_UNLOCK_NO_MONEY,
		                              PPropertyValue(ground->GetUnlockCost()), PPropertyValue(GetMoney()));
	}
	AskOrTell(title, message, isQuestion, m_oResponseListener, this,
	          isQuestion ? OnUnlockGroundResponse : OnUnlockGroundDisallowedResponse);
	return true;
}

bool AFossilHuntDialog::OnZoomGroundMap()
{
	const auto* site = static_cast<AFossilHuntDigSite*>(m_pGroundMap->GetSelectedRegion());
	m_pWorldMap->SetFixedSelectedRegion(false);
	SelectHuntingGround(site != nullptr ? site->GetHuntGround() : nullptr);
	ASoundManager::GetInstance()->PlaySound(SOUND_ZOOM_OUT);
	return true;
}

bool AFossilHuntDialog::OnBuyTeam()
{
	if (IsSiteB())
		return false;
	int cost;
	bool isMaximum;
	GetCostForNextTeam(cost, isMaximum);
	if (IsParkClosed())
		AskOrTell(GetText(TITLE_NOT_POSSIBLE), GetText(TEXT_BUY_TEAM_PARK_CLOSED), false, m_oResponseListener, this,
		          nullptr);
	else if (isMaximum)
		AskOrTell(GetText(TITLE_NOT_POSSIBLE), GetText(TEXT_ALL_TEAMS), false, m_oResponseListener, this, nullptr);
	else if (GetMoney() >= cost)
		AskOrTell(GetText(TITLE_QUESTION), ALocale::FormatTags(TEXT_BUY_TEAM, PPropertyValue(cost)), true,
		          m_oResponseListener, this, OnBuyTeamResponse);
	else
		AskOrTell(GetText(TITLE_NO_MONEY), ALocale::FormatTags(TEXT_BUY_TEAM_NO_MONEY, PPropertyValue(cost)), false,
		          m_oResponseListener, this, nullptr);
	return true;
}

void AFossilHuntDialog::GetCostForNextTeam(int& cost, bool& isMaximum)
{
	using Constants = AConstantTypes;
	const int teams = GetManager().GetMaxTeams();
	isMaximum = teams >= AConstants::GetIntConstant(Constants::FossilHuntMaxNumTeams);
	cost = 0;
	if (isMaximum)
		return;
	const int bought = teams - AConstants::GetIntConstant(Constants::FossilHuntStartNumTeams);
	cost = AConstants::GetIntConstant(Constants::FossilHuntBuyTeamBaseCost);
	if (bought > 0)
		cost += AConstants::GetIntConstant(Constants::FossilHuntBuyTeamStepCost) * bought;
	cost += AConstants::GetIntConstant(Constants::FossilHuntBuyTeamDoublingCost) *
	        Toshi::TMath::RoundToInt(Toshi::TMath::Pow(2.0f, static_cast<float>(bought)));
}

bool TSTDCALL AFossilHuntDialog::OnUnlockGroundResponse(AFossilHuntDialog* dialog, AMessagePopupState*,
                                                        AMessagePopupState::ResponseEvent* event)
{
	dialog->m_pWorldMap->SetFixedSelectedRegion(false);
	if (event->m_eCommand != AGUICommands::COMMAND_YES)
		return false;
	auto* ground = static_cast<AFossilHuntGround*>(dialog->m_pWorldMap->GetSelectedRegion());
	ground->UnlockGround();
	if (!ground->IsLinkedToGroundSet())
	{
		AParkManager::GetPlayerInfo()->HaveCost(ground->GetUnlockCost(), APlayerInfo::MONEY_DINOSAURS);
		dialog->OnZoomWorldMap();
		return false;
	}
	GetManager().FindHuntingGroundSetForGround(ground)->UserChosen(ground);
	if (IsSiteB())
		AParkManager::GetDNAManager()->GetDinoList()->CheatGiveValidFullDNA();
	dialog->SelectHuntingGround(ground);
	// The pop-up is still open and got the hint.
	ARootState& popup = GetState();
	popup.GetParent()->GetHUDState().SetHintMessage(popup.GetHUDState().GetHintMessage(), 0.0f);
	return false;
}

bool TSTDCALL AFossilHuntDialog::OnUnlockGroundDisallowedResponse(AFossilHuntDialog* dialog, AMessagePopupState*,
                                                                  AMessagePopupState::ResponseEvent*)
{
	dialog->m_pWorldMap->SetFixedSelectedRegion(false);
	return false;
}

bool TSTDCALL AFossilHuntDialog::OnBuyTeamResponse(AFossilHuntDialog*, AMessagePopupState*,
                                                   AMessagePopupState::ResponseEvent* event)
{
	if (event->m_eCommand != AGUICommands::COMMAND_YES)
		return false;
	int cost;
	bool isMaximum;
	GetCostForNextTeam(cost, isMaximum);
	AParkManager::GetPlayerInfo()->HaveCost(cost, APlayerInfo::MONEY_DINOSAURS);
	GetManager().SetMaxTeams(GetManager().GetMaxTeams() + 1);
	return false;
}

bool TSTDCALL AFossilHuntDialog::OnButtonBuyTeamAction(AFossilHuntDialog* dialog, PGUIPushButton*,
                                                       Toshi::TGUIActionEvent*)
{
	dialog->OnBuyTeam();
	return true;
}

bool TSTDCALL AFossilHuntDialog::OnButtonBackAction(AFossilHuntDialog* dialog, PGUIPushButton*, Toshi::TGUIActionEvent*)
{
	if (IsVisible(*dialog->m_pGroundMap))
		dialog->SelectHuntingGround(nullptr);
	else if (IsVisible(*dialog->m_pWorldMap))
		GetState().RemoveSelf();
	return true;
}
