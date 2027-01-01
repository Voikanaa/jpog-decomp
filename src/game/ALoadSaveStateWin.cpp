#include "game/ALoadSaveStateWin.h"

#include "game/ADefaultState.h"
#include "game/AGUIInputContext.h"
#include "game/AGUISystem.h"
#include "game/ALocale.h"
#include "game/AMessagePopup.h"
#include "game/AMusicManager.h"
#include "game/ASaveData.h"
#include "game/ASoundManager.h"
#include "game/ParkState.h"
#include "game/PushButtonListener.h"
#include "game/SaveItem.h"
#include "game/StateLink.h"
#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUIItemChangeEvent.h"
#include "pguicore/PGUIListBox.h"
#include "pguicore/PGUIPushButton.h"
#include "pguicore/PGUISliderBar.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/input/TInputDevice.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/file/TNativeFile.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TGUIWidget;
using Toshi::TLString;
using Toshi::TObject;
using Toshi::TSystem;
using Toshi::TWString;

JPOG_DEFINE_CLASS(ALoadSaveStateWin, ALoadSaveState)

namespace
{

constexpr const char* DIRECTORY = "Data\\SaveGame";
constexpr const char* DIRECTORY_PREFIX = "Data\\SaveGame\\";
constexpr const char* EXTENSION = ".sav";
constexpr int EXTENSION_LENGTH = 4;
constexpr unsigned int FILES_AND_DIRECTORIES = 3;
constexpr auto HUD = static_cast<AGUIGameHUD::HUDComponents>(0x4008);
constexpr int TEXT_OVERWRITE = 0x4431;
constexpr int TEXT_LOADING = 0x4432;
constexpr int TEXT_DELETE = 0x4435;
constexpr int KEY_NUMPAD_ENTER = 0x2006A;
constexpr float MAX_STARS = 5.0f;
constexpr float MUSIC_FADE = 1000.0f;

TCString GetFileName(const TLString& name)
{
	return TCString(name.GetLocalisedString());
}

} // namespace

bool ALoadSaveStateWin::m_bSaveAsText = false;

ALoadSaveStateWin::ALoadSaveStateWin() = default;

ALoadSaveStateWin::ALoadSaveStateWin(unsigned int mode) : ALoadSaveState(mode)
{
	ClearMode(MODE_NO_LIST);
	Toshi::TCStringPool& names = *TSystem::GetCStringPool();
	Toshi::TLocale& locale = *TSystem::GetLocale();
	m_pDialog = AGUISystem::GetGUISystem()->GetSkuDialog("LoadSaveGame");
	const auto find = [&](const char* name) { return m_pDialog->FindNamedChild(names.Get(name)); };
	m_pInfoPanel = find("InfoPanel");
	m_pMoney = find("Money");
	m_pYear = find("Year");
	m_pMonth = find("Month");
	m_pStars = static_cast<PGUISliderBar*>(find("Stars"));
	// UpdateInfoPanel writes into these texts.
	m_pMoney->SetParameter(0, locale.GetVolatile(TWString("")));
	m_pYear->SetParameter(0, locale.GetVolatile(TWString("")));
	m_pStars->SetRange(0.0f, MAX_STARS);
	m_pGameType = find("GameType");
	m_pGameType->SetState(TGUIWidget::STATE_VISIBLE, 0u);
	m_pList = static_cast<PGUIListBox*>(find("GameList"));
	AGUIInputContext::AddWidgetAction(m_pList, Toshi::TInputDeviceKeyboard::KEY_RETURN, AGUICommands::COMMAND_START);
	AGUIInputContext::AddWidgetAction(m_pList, KEY_NUMPAD_ENTER, AGUICommands::COMMAND_START);
	m_pSelectButton = find("SelectButton");
	m_pDeleteButton = find("DeleteButton");
	m_oRowListener.Connect(m_pList->GetItemChangeEmitter(), this, OnRowChange, 0);
	jpog::ListenToPushButton(m_oSelectListener, *m_pDialog, "SelectButton", this, OnSelectButton);
	jpog::ListenToPushButton(m_oDeleteListener, *m_pDialog, "DeleteButton", this, OnDeleteButton);
	m_pInfoPanel->SetState(TGUIWidget::STATE_VISIBLE, 0u);
	m_pHeading = find("Heading");
	const TLString title = locale.Get((m_uiMode & MODE_SAVE) != 0 ? "Menu_Start_SaveGame" : "Menu_Start_LoadGame");
	m_pHeading->SetParameter(0, title);
	m_pSelectButton->SetParameter(0, title);
	m_pFileSystem = Toshi::TFileManager::GetFileManager()->FindFileSystem("local");
}

// Quirk `load-label-order`: the original asks for the label of the money before it clears that of the year.
ALoadSaveStateWin::~ALoadSaveStateWin()
{
	if (m_pMoney == nullptr)
		return;
	m_pMoney->SetParameter(0, TLString());
	m_pYear->SetParameter(0, TLString());
}

void ALoadSaveStateWin::SaveAsText(bool isText)
{
	m_bSaveAsText = isText;
}

bool ALoadSaveStateWin::ProcessCommand(AGUICommands::eSimJPCommandEnum command, TGUIWidget* widget)
{
	if (command == AGUICommands::COMMAND_START)
	{
		HandleSelect();
		return true;
	}
	if (command != AGUICommands::COMMAND_CANCEL)
		return ARootState::ProcessCommand(command, widget);
	// Quirk `load-cancel-delete`: it only cancels the question whether to overwrite a game, not the one whether to
	// delete it.
	if ((m_uiMode & MODE_QUESTION) != 0 && (m_uiMode & MODE_OVERWRITE) != 0)
	{
		ClearMode(MODE_QUESTION | MODE_OVERWRITE);
		RemovePopup(false);
	}
	return true;
}

bool ALoadSaveStateWin::OnUpdate(float deltaTime)
{
	if ((m_uiMode & MODE_QUESTION) != 0)
	{
		if (m_pPopup->GetCommand() != AGUICommands::COMMAND_NOT_FOUND)
		{
			RemovePopup(false);
			m_eAnswer = m_pPopup->GetCommand();
			m_pPopup->ClearSelection();
			ClearMode(MODE_QUESTION);
		}
	}
	else if ((m_uiMode & MODE_OVERWRITE) != 0)
	{
		ClearMode(MODE_OVERWRITE);
		if (m_eAnswer == AGUICommands::COMMAND_YES)
		{
			// Quirk `save-overwrite-first`: the old file goes before the new one is there, so a game that can't be
			// saved is lost.
			DeleteGame();
			SaveGame(); // can delete this state
			return true;
		}
	}
	else if ((m_uiMode & MODE_DELETE) != 0)
	{
		ClearMode(MODE_DELETE);
		if (m_eAnswer == AGUICommands::COMMAND_YES)
			DeleteGame();
	}
	else if ((m_uiMode & MODE_LOADED) != 0)
	{
		// Quirk `load-stuck`: in the main menu nothing removes the message when a game can't be loaded, so the player
		// is stuck.
		if ((m_uiMode & MODE_IN_PARK) != 0)
		{
			RemovePopup(false);
			ReturnToExactState(ADefaultState::m_sClass); // deletes this state
			return true;
		}
	}
	else if ((m_uiMode & MODE_LOADING) != 0 && LoadGame())
		return true;
	return ARootState::OnUpdate(deltaTime);
}

bool ALoadSaveStateWin::LoadGame()
{
	ASaveData save;
	if (save.Open(DIRECTORY, GetFileName(m_oSelectedName), TWString("")))
	{
		jpog::ResetForNewGame();
		ASoundManager::GetInstance()->StopAllSounds();
		AMusicManager::GetInstance()->StopAllMusic(MUSIC_FADE);
		jpog::SetNewPark(false);
		if ((m_uiMode & MODE_IN_PARK) == 0)
		{
			RemovePopup(false);
			ARootState* root = ReturnToExactState(ARootState::m_sClass); // deletes this state
			root->TransferControl(jpog::CreateDefaultState());
			save.Deserialise();
			save.Destroy();
			return true;
		}
		save.Deserialise();
		save.Destroy();
	}
	SetMode(MODE_LOADED);
	ClearMode(MODE_LOADING);
	return false;
}

void ALoadSaveStateWin::OnInsertion()
{
	ALoadSaveState::OnInsertion();
	GetHUDState().SetHUD(HUD);
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_BACK, AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE,
	                                 AGUICommands::COMMAND_NONE);
	m_pDialog->SetPositionCenter();
}

void ALoadSaveStateWin::OnRemoval()
{
	ALoadSaveState::OnRemoval();
}

void ALoadSaveStateWin::OnActivate()
{
	if (RefreshGameList() == 0)
		m_pInfoPanel->SetState(TGUIWidget::STATE_VISIBLE, 0u);
	FillGameList();
	const auto* item = static_cast<jpog::SaveItem*>(m_pList->GetSelectedItem());
	UpdateInfoPanel(item != nullptr ? item->m_oName : TLString());
	ALoadSaveState::OnActivate();
	m_pDialog->SetState(TGUIWidget::STATE_VISIBLE, TGUIWidget::STATE_VISIBLE);
	m_pDialog->RequestFocus();
}

void ALoadSaveStateWin::OnDeactivate()
{
	m_pDialog->SetState(TGUIWidget::STATE_VISIBLE, 0u);
	ALoadSaveState::OnDeactivate();
}

bool TSTDCALL ALoadSaveStateWin::OnRowChange(ALoadSaveStateWin* state, PGUIListBox*, Toshi::PGUIItemChangeEvent* event)
{
	const auto* item = static_cast<jpog::SaveItem*>(event->m_pItem);
	state->UpdateInfoPanel(item != nullptr ? item->m_oName : TLString());
	return true;
}

void ALoadSaveStateWin::Ask(int question, unsigned int mode)
{
	TLString heading;
	DisplayPopup(heading, TSystem::GetLocale()->Get(question), AGUICommands::COMMAND_YES, AGUICommands::COMMAND_NO,
	             AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE, false, false);
	SetMode(mode | MODE_QUESTION);
}

bool TSTDCALL ALoadSaveStateWin::OnDeleteButton(ALoadSaveStateWin* state, PGUIPushButton*, Toshi::TGUIActionEvent*)
{
	if ((state->m_uiMode & MODE_QUESTION) == 0)
		state->Ask(TEXT_DELETE, MODE_DELETE);
	return true;
}

bool TSTDCALL ALoadSaveStateWin::OnSelectButton(ALoadSaveStateWin* state, PGUIPushButton*, Toshi::TGUIActionEvent*)
{
	state->HandleSelect();
	return true;
}

// Quirk `load-count`: the original never sets the count to zero, so it isn't 0 without any files either. That only
// matters for hiding the panel, which UpdateInfoPanel does too.
int ALoadSaveStateWin::RefreshGameList()
{
	TCString file;
	bool isFound = m_pFileSystem->GetFirstFile(DIRECTORY, file, FILES_AND_DIRECTORIES);
	DeleteSaveHeaders();
	int count = 0;
	for (; isFound; isFound = m_pFileSystem->GetNextFile(file, FILES_AND_DIRECTORIES))
	{
		const int nameLength = file.Length() - EXTENSION_LENGTH;
		if (file.Mid(nameLength, EXTENSION_LENGTH).CompareNoCase(EXTENSION, -1) != 0)
			continue;
		const TLString name = TSystem::GetLocale()->GetTemporary(TWString(file.Mid(0, nameLength)));
		auto* header = new ASaveHeader;
		if (Toshi::TFile* save = m_pFileSystem->CreateFile(TCString(DIRECTORY_PREFIX) + file, 1))
		{
			header->m_uiDate = save->GetDate();
			Toshi::TFile::Destroy(save);
		}
		UpdateHeaderInfo(name, *header);
		s_oSaveHeaders.Insert(header);
		++count;
	}
	return count;
}

void ALoadSaveStateWin::UpdateHeaderInfo(const TLString& name, ASaveHeader& header)
{
	ASaveData save;
	if (!save.Open(DIRECTORY, GetFileName(name), TWString("")))
		return; // Quirk `load-nameless`: the game is in the list without a name
	header.m_oName = name;
	header.m_iYear = save.GetHeaderGameYear();
	header.m_iMonth = save.GetHeaderGameMonth();
	header.m_iMoney = save.GetHeaderPlayerMoney();
	header.m_oType = save.GetHeaderSaveType();
	Toshi::TLocale* locale = TSystem::GetLocale();
	if (header.m_oType == locale->Get("Mission_ParkName"))
		header.m_oType = locale->Get("FrontEndMainMenu_New_Island");
	else if (header.m_oType == locale->Get("Mission_SiteBName"))
		header.m_iMoney = 0; // Quirk `load-site-b-money`
	// Half stars.
	header.m_fRating = static_cast<float>(static_cast<int>(save.GetHeaderParkRating() * 10.0f + 0.5f)) / 2.0f;
}

void ALoadSaveStateWin::UpdateInfoPanel(const TLString& name)
{
	m_oSelectedName = name;
	const bool isNone = name.GetLocalisedString().IsEmpty();
	const bool isGame = !isNone && name != TSystem::GetLocale()->Get(jpog::TEXT_NEW_SAVE);
	m_pInfoPanel->SetState(TGUIWidget::STATE_VISIBLE, isGame);
	m_pGameType->SetState(TGUIWidget::STATE_VISIBLE, isGame);
	m_pSelectButton->SetState(TGUIWidget::STATE_ENABLED, !isNone);
	m_pDeleteButton->SetState(TGUIWidget::STATE_ENABLED, isGame);
	const ASaveHeader* header = isGame ? FindSaveHeader(name) : nullptr;
	if (header != nullptr)
	{
		m_pStars->SetCurrentValue(header->m_fRating);
		m_pYear->GetParameter(0).GetTLString().GetVolatileString().Format(TWString("%d"), header->m_iYear);
		m_pMonth->SetParameter(0, ALocale::GetMonthNameShort(header->m_iMonth));
		ALocale::FormatMoney(header->m_iMoney, m_pMoney->GetParameter(0).GetTLString().GetVolatileString());
		m_pGameType->SetParameter(0, PPropertyValue(header->m_oType));
		m_pInfoPanel->Layout(-1, -1);
		m_pInfoPanel->Pack();
	}
	m_pInfoPanel->Layout(-1, -1);
	m_pInfoPanel->Pack();
}

void ALoadSaveStateWin::DeleteGame()
{
	if (m_oSelectedName == TSystem::GetLocale()->Get(jpog::TEXT_NEW_SAVE))
		return;
	const ASaveHeader* header = FindSaveHeader(m_oSelectedName);
	if (header == nullptr)
		return;
	const TCString path = TCString(DIRECTORY_PREFIX) + GetFileName(m_oSelectedName);
	for (const char* extension : {EXTENSION, ".s00", ".s01", ".s02"})
		m_pFileSystem->RemoveFile(path + extension);
	PGUIItemData* item = header->m_pItem;
	// Removing the item selects another one, which changes m_oSelectedName.
	DeleteSaveHeader(m_oSelectedName);
	m_pList->RemoveItem(item);
	m_pList->RefreshItemList();
}

void ALoadSaveStateWin::SaveGame()
{
	const TWString name = CreateSaveName();
	ASaveData save;
	// Quirk `save-silent-failure`: the player isn't told if that fails.
	if (!save.CreateNew(DIRECTORY, TCString(name), TWString(""),
	                    m_bSaveAsText ? ASaveData::SAVEFILE_TEXT : ASaveData::SAVEFILE_BINARY))
		return;
	save.Serialise();
	RemoveSelf(); // deletes this state
}

void ALoadSaveStateWin::HandleSelect()
{
	if ((m_uiMode & MODE_LOADING) == 0 && (m_uiMode & MODE_LOAD) != 0)
	{
		// The next update loads the game, when the message is on the screen.
		SetMode(MODE_LOADING);
		TLString heading;
		DisplayPopup(heading, TSystem::GetLocale()->Get(TEXT_LOADING), AGUICommands::COMMAND_NONE,
		             AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE, false, false);
		return;
	}
	if ((m_uiMode & MODE_SAVE) == 0)
		return;
	static_cast<Toshi::TNativeFileSystem*>(m_pFileSystem)->MakeDirectory(DIRECTORY);
	if (m_oSelectedName == TSystem::GetLocale()->Get(jpog::TEXT_NEW_SAVE))
		SaveGame(); // can delete this state
	else
		Ask(TEXT_OVERWRITE, MODE_OVERWRITE);
}
