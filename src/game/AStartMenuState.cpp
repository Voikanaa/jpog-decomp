#include "game/AStartMenuState.h"

#include "game/AGUIMenuItem.h"
#include "game/ALoadSaveState.h"
#include "game/AMissionController.h"
#include "game/AModalDialogState.h"
#include "game/AParkManager.h"
#include "game/ASoundManager.h"
#include "game/AWeatherManager.h"
#include "game/AWindowsOptionsDialog.h"
#include "game/ParkState.h"
#include "pguicore/PGUIDialog.h"
#include "ppropertyparser/PProperties.h"
#include "ppropertyparser/PPropertyReader.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TLocale;
using Toshi::TLString;
using Toshi::TObject;
using Toshi::TSystem;
using Toshi::TWString;

JPOG_DEFINE_CLASS(AStartMenuState, AMenuState)

Toshi::TGUIWidget* AStartMenuState::ms_pBackgroundMask = nullptr;

namespace
{

constexpr unsigned int HUD_NEIGHBOUR = 0x40;
constexpr unsigned int MODE_LOAD = 0xD; // of ALoadSaveState
constexpr unsigned int MODE_SAVE = 0xE;
constexpr int TEXT_WARNING = 0x100A;
constexpr int TEXT_LEAVE_PARK = 0x140E;
constexpr int TEXT_LOAD_GAME = 0x140F;
constexpr float POPUP_SECONDS = 60.0f;
constexpr int DEBUG_MENUS = 3;
constexpr int DEBUG_MENU_SIZE = 12;

AMessagePopupState* AskPlayer(int text)
{
	TLocale* locale = TSystem::GetLocale();
	return new AMessagePopupState(locale->Get(TEXT_WARNING), locale->Get(text), AGUICommands::COMMAND_NO, false,
	                              AGUICommands::COMMAND_YES, AGUICommands::COMMAND_NO, AGUICommands::COMMAND_NONE,
	                              AGUICommands::COMMAND_NONE, false, POPUP_SECONDS);
}

} // namespace

AStartMenuState::AStartMenuState() : AMenuState(AGUISystem::MENU_START)
{
	Toshi::TCStringPool* pool = TSystem::GetCStringPool();
	m_pSaveItem = m_pItem->FindChildItem(pool->Get("SaveGame"), true);
	m_pLoadItem = m_pItem->FindChildItem(pool->Get("LoadGame"), true);
	m_pLeaveItem = m_pItem->FindChildItem(pool->Get("LeavePark"), true);
	m_pOptionsItem = m_pItem->FindChildItem(pool->Get("Options"), true);
	if (ms_pBackgroundMask == nullptr)
		ms_pBackgroundMask = AGUISystem::GetGUISystem()->GetSkuDialog("BackgroundMask");
	GenerateDebugMenu();
}

AStartMenuState::~AStartMenuState() = default;

bool AStartMenuState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, Toshi::TGUIWidget* widget)
{
	if (command == AGUICommands::COMMAND_CANCEL || command == AGUICommands::COMMAND_BACK ||
	    command == AGUICommands::COMMAND_CLOSE || command == AGUICommands::COMMAND_START)
	{
		RemoveSelf();
		return true;
	}
	return AMenuState::ProcessCommand(command, widget);
}

// Pauses the park. The original also tells the terrain shader, which does nothing then.
void AStartMenuState::OnInsertion()
{
	AParkManager::GetParkManager()->Pause(true);
	AParkManager::GetWeatherManager()->SetAestheticsPaused(true);
	ASoundManager::Pause(true);
	AMenuState::OnInsertion();
	AGUIGameHUD& hud = GetHUDState();
	hud.SetHUD(static_cast<AGUIGameHUD::HUDComponents>(hud.GetHUD() & ~HUD_NEIGHBOUR));
}

void AStartMenuState::OnRemoval()
{
	ASoundManager::UnPause(true);
	AParkManager::GetParkManager()->Pause(false);
	AParkManager::GetWeatherManager()->SetAestheticsPaused(false);
	AMenuState::OnRemoval();
}

void AStartMenuState::OnActivate()
{
	AMenuState::OnActivate();
}

void AStartMenuState::OnDeactivate()
{
	AMenuState::OnDeactivate();
}

void AStartMenuState::DoMenuCommand(AGUIMenuItem* item)
{
	if (item == m_pLoadItem)
	{
		AMessagePopupState* popup = AskPlayer(TEXT_LOAD_GAME);
		m_oLoadListener.Connect(&popup->GetResponseEmitter(), this, OnLoadGameResponse, 0);
		TransferControl(popup);
	}
	else if (item == m_pSaveItem)
		GetParent()->TransferControl(ALoadSaveState::CreateState(MODE_SAVE)); // deletes this state
	else if (item == m_pLeaveItem)
	{
		AMessagePopupState* popup = AskPlayer(TEXT_LEAVE_PARK);
		m_oLeaveListener.Connect(&popup->GetResponseEmitter(), this, OnLeaveParkResponse, 0);
		TransferControl(popup);
	}
	else if (item == m_pOptionsItem)
		TransferControl(new AModalDialogState(&AWindowsOptionsDialog::m_sClass));
	else
		RemoveSelf();
}

void AStartMenuState::DoMenuChange(AGUIMenuItem*)
{
}

AMenuState::MenuPosition AStartMenuState::GetMenuPosition()
{
	return POSITION_TOP_LEFT;
}

void TSTDCALL AStartMenuState::GenerateDebugMenu()
{
}

void TSTDCALL AStartMenuState::GenerateDinoDebugList(AGUIMenuItem* menu)
{
	constexpr unsigned int STATE = Toshi::TGUIWidget::STATE_ENABLED | Toshi::TGUIWidget::STATE_VISIBLE;
	TLocale* locale = TSystem::GetLocale();
	AGUIMenuItem* menus[DEBUG_MENUS];
	for (int i = 0; i < DEBUG_MENUS; ++i)
	{
		TCString name;
		name.Format("Dinos %d", i + 1);
		menus[i] = menu->AddItem(locale->GetTemporary(TWString(name.GetString(0))), AGUIMenuItem::ITEM_COMMAND, STATE);
	}
	PPropertyReader reader;
	PProperties properties;
	if (!reader.Load(TCString("Data/DinoList.ini"), properties))
		return;
	const PPropertyValue* list = properties.GetProperty(TSystem::GetCStringPool()->Get("DinoList"));
	const PPropertyValueArray* species = list != nullptr ? list->GetArray() : nullptr;
	if (species == nullptr || !species->CanBeTypeArray(PPropertyValue::TYPE_TPCSTRING, -1))
		return;
	for (int i = 0; i < species->GetValues().GetSize(); ++i)
	{
		const Toshi::TPCString& name = species->GetValues()[i].GetTPCString();
		const TLString text = locale->GetTemporary(TWString(name->GetString(0)));
		menus[i / DEBUG_MENU_SIZE]->AddItem(new AGUIMenuItem(nullptr, name, TLString(), PPropertyValue(text),
		                                                     PPropertyValue(), AGUIMenuItem::ITEM_UNIT, STATE));
	}
}

bool TSTDCALL AStartMenuState::OnLeaveParkResponse(AStartMenuState* state, AMessagePopupState*,
                                                   AMessagePopupState::ResponseEvent* event)
{
	if (event->m_eCommand != AGUICommands::COMMAND_YES)
	{
		state->RemoveSelf();
		return false;
	}
	ASoundManager::GetInstance()->StopAllSounds();
	if (jpog::IsMissionRunning())
		AMissionController::GetInstance()->EndCurrentMission();
	state->ReturnToFrontEnd();
	return false;
}

bool TSTDCALL AStartMenuState::OnLoadGameResponse(AStartMenuState* state, AMessagePopupState*,
                                                  AMessagePopupState::ResponseEvent* event)
{
	if (event->m_eCommand != AGUICommands::COMMAND_YES)
	{
		state->RemoveSelf();
		return false;
	}
	state->RemoveChild();
	state->GetParent()->TransferControl(ALoadSaveState::CreateState(MODE_LOAD));
	return false;
}
