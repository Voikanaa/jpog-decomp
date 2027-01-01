#include "game/ALoadSaveState.h"

#include "game/AGUISystem.h"
#include "game/ALoadSaveStateWin.h"
#include "game/AMessagePopup.h"
#include "game/AMissionController.h"
#include "game/AParkManager.h"
#include "game/ASoundManager.h"
#include "game/ParkState.h"
#include "game/RenderLink.h"
#include "game/SaveItem.h"
#include "pguicore/PGUIDialog.h"
#include "pguicore/PGUIListBox.h"
#include "pguicore/PGUISliderBar.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TGUIWidget;
using Toshi::TLString;
using Toshi::TObject;
using Toshi::TSystem;
using Toshi::TWString;

JPOG_DEFINE_CLASS(ALoadSaveState, ARootState)

namespace
{

constexpr int MATERIAL_LIBRARY = 6;
constexpr int TEXT_JANUARY = 0x1C1F; // "Jan"
constexpr int TEXT_PM = 0x1C3A;
constexpr int TEXT_AM = 0x1C3B;
constexpr float UPDATE_STEP = 15.0f; // the progress between two frames

} // namespace

const char* const ALoadSaveState::s_csSaveName = "JPSave";
// Quirk `save-progress-shared`: of the popup of the first state. It stays valid, as the GUI interface keeps the dialog
// for the next one.
PGUISliderBar* ALoadSaveState::s_pProgress = nullptr;
float ALoadSaveState::s_fLastUpdate = 0.0f;
float ALoadSaveState::s_fProgress = 0.0f;
int ALoadSaveState::s_iSaveSize = 0;
Toshi::TSortedArray<ALoadSaveState::ASaveHeader*, ALoadSaveState::ASaveSortFunctor> ALoadSaveState::s_oSaveHeaders(10);

ALoadSaveState::ALoadSaveState() : ALoadSaveState(MODE_LOAD)
{
}

ALoadSaveState::ALoadSaveState(unsigned int mode)
    : m_pPopup(std::make_unique<AMessagePopup>("ASaveLoadPopup")), m_uiMode(mode)
{
	if (s_pProgress == nullptr)
		s_pProgress = static_cast<PGUISliderBar*>(
		    m_pPopup->GetGUIDialog()->FindNamedChild(TSystem::GetCStringPool()->Get("ProgressSlider")));
	s_pProgress->SetState(TGUIWidget::STATE_VISIBLE, 0u);
}

ALoadSaveState::~ALoadSaveState()
{
	for (TGUIWidget* label : {m_pMoney, m_pYear, m_pGameType, m_pHeading})
	{
		if (label != nullptr)
			label->SetParameter(0, TLString());
	}
	if (m_pList != nullptr)
	{
		m_pList->DeleteItemList();
		m_pList->RemoveAllItems();
	}
	m_pPopup.reset();
	// Quirk `save-destructor`: the original crashes here without a dialog, which is how CreateObject makes the state.
	if (m_pDialog != nullptr)
		m_pDialog->InvalidateComponentCache(true);
}

ALoadSaveState* ALoadSaveState::CreateState(unsigned int mode)
{
	return new ALoadSaveStateWin(mode);
}

void ALoadSaveState::OnInsertion()
{
	ARootState::OnInsertion();
	if (AParkManager::GetParkManager() != nullptr)
	{
		AParkManager::SafePause(true);
		ASoundManager::Pause(true);
	}
	jpog::LoadMaterialLibrary(MATERIAL_LIBRARY);
	GetHUDState().SetBackgroundMatLib("Data/Matlibs/bkg_option.tml");
	AGUISystem* system = AGUISystem::GetGUISystem();
	m_pDialog->Layout(-1, -1);
	m_pDialog->Pack();
	system->AddDialog(m_pDialog);
	m_pDialog->SetPosition(0, 0);
	system->PushDialog(AGUISystem::DIALOG_LARGE);
}

void ALoadSaveState::DeleteSaveHeaders()
{
	for (int i = 0; i < s_oSaveHeaders.GetNumElements(); ++i)
		delete s_oSaveHeaders[i];
	s_oSaveHeaders.Clear(); // the original also frees the memory
}

void ALoadSaveState::OnRemoval()
{
	AGUISystem* system = AGUISystem::GetGUISystem();
	if (m_pDialog != nullptr)
		system->RemoveDialog(m_pDialog);
	DeleteSaveHeaders();
	if (m_pList != nullptr)
		m_pList->RemoveAllItems();
	if (AParkManager::GetParkManager() != nullptr)
	{
		AParkManager::SafePause(false);
		ASoundManager::UnPause(true);
	}
	jpog::UnloadMaterialLibrary(MATERIAL_LIBRARY);
	system->PopDialog();
	ARootState::OnRemoval();
}

void ALoadSaveState::OnActivate()
{
	jpog::SetParkVisible(false);
	ARootState::OnActivate();
}

void ALoadSaveState::OnDeactivate()
{
	jpog::SetParkVisible(true);
	ARootState::OnDeactivate();
}

void ALoadSaveState::DisplayPopup(TLString& heading, TLString message, AGUICommands::eSimJPCommandEnum button1,
                                  AGUICommands::eSimJPCommandEnum button2, AGUICommands::eSimJPCommandEnum button3,
                                  AGUICommands::eSimJPCommandEnum button4, bool showsProgress, bool drawsNow)
{
	SetMode(MODE_POPUP);
	m_pPopup->SetButtonCommands(button1, button2, button3, button4);
	m_pPopup->SetHeading(heading);
	m_pPopup->SetMessage(message);
	constexpr auto NO = AGUICommands::COMMAND_NO;
	if (button1 == NO || button2 == NO || button3 == NO || button4 == NO)
		m_pPopup->SetDefaultCommand(NO);
	s_pProgress->SetState(TGUIWidget::STATE_VISIBLE, showsProgress);
	s_pProgress->SetCurrentValue(0.0f);
	s_pProgress->SetPlaceMode(showsProgress ? TGUIWidget::PLACE_MANAGED : TGUIWidget::PLACE_FIXED);

	AGUISystem* system = AGUISystem::GetGUISystem();
	Toshi::TGUIScreen* screen = system->GetScreen();
	PGUIDialog* dialog = m_pPopup->GetGUIDialog();
	dialog->Layout(-1, -1);
	dialog->Pack();
	dialog->SetPosition((screen->GetWidth() - dialog->GetWidth()) / 2, (screen->GetHeight() - dialog->GetHeight()) / 2);
	system->AddDialog(dialog);
	dialog->SetState(TGUIWidget::STATE_VISIBLE, TGUIWidget::STATE_VISIBLE);
	dialog->RequestFocus();
	screen->GrabFocus(dialog);
	if (drawsNow)
		jpog::DrawFrame();
}

void ALoadSaveState::RemovePopup(bool drawsNow)
{
	ClearMode(MODE_POPUP);
	AGUISystem::GetGUISystem()->RemoveDialog(m_pPopup->GetGUIDialog());
	if (drawsNow)
		jpog::DrawFrame();
}

int ALoadSaveState::RefreshGameList()
{
	return 0;
}

void ALoadSaveState::UpdateInfoPanel(const TLString&)
{
}

void ALoadSaveState::FillGameList()
{
	if ((m_uiMode & MODE_NO_LIST) != 0)
		return;
	const TLString newGame = TSystem::GetLocale()->Get(jpog::TEXT_NEW_SAVE);
	m_pList->RemoveAllItems();
	if ((m_uiMode & MODE_SAVE) != 0)
		m_pList->AddItem(new jpog::SaveItem(newGame, -1));
	for (int i = 0; i < s_oSaveHeaders.GetNumElements(); ++i)
	{
		ASaveHeader& header = *s_oSaveHeaders[i];
		header.m_pItem = new jpog::SaveItem(header.m_oName, header.m_i28);
		m_pList->AddItem(header.m_pItem);
		if ((m_uiMode & MODE_LOAD) != 0 && i == 0)
			UpdateInfoPanel(header.m_oName);
	}
	m_pList->RefreshItemList();
}

void ALoadSaveState::ClearMode(unsigned int mode)
{
	m_uiMode &= ~mode;
}

void ALoadSaveState::SetMode(unsigned int mode)
{
	m_uiMode |= mode;
}

unsigned int ALoadSaveState::GetMode()
{
	return m_uiMode;
}

void ALoadSaveState::StartProgress(float maximum)
{
	if (s_pProgress == nullptr)
		return;
	s_fProgress = 0.0f;
	s_pProgress->SetCurrentValue(0.0f);
	s_pProgress->SetMaximumValue(maximum);
	jpog::DrawFrame();
}

// Quirk `save-progress-dead`: nothing sets the size, so the bar never moves.
void ALoadSaveState::UpdateProgress(float amount)
{
	if (s_pProgress == nullptr || s_iSaveSize <= 0)
		return;
	s_fProgress += amount;
	s_pProgress->SetCurrentValue(s_fProgress);
	if (s_fProgress - s_fLastUpdate > UPDATE_STEP)
	{
		s_fLastUpdate = s_fProgress;
		jpog::DrawFrame();
	}
}

void ALoadSaveState::FinishProgress()
{
	if (s_pProgress == nullptr)
		return;
	s_pProgress->SetCurrentValue(s_pProgress->GetMaximumValue());
	jpog::DrawFrame();
}

ALoadSaveState::ASaveHeader* ALoadSaveState::FindSaveHeader(const TLString& name)
{
	for (int i = 0; i < s_oSaveHeaders.GetNumElements(); ++i)
	{
		if (s_oSaveHeaders[i]->m_oName == name)
			return s_oSaveHeaders[i];
	}
	return nullptr;
}

bool ALoadSaveState::DeleteSaveHeader(const TLString& name)
{
	for (int i = 0; i < s_oSaveHeaders.GetNumElements(); ++i)
	{
		ASaveHeader* header = s_oSaveHeaders[i];
		if (header->m_oName == name)
		{
			s_oSaveHeaders.RemoveAt(i);
			delete header;
			return true;
		}
	}
	return false;
}

// Quirk `save-midnight`: twelve o'clock at night is "0:00" with the text for the morning.
TWString ALoadSaveState::CreateSaveName()
{
	Toshi::TLocale* locale = TSystem::GetLocale();
	AMissionController& missions = *AMissionController::GetInstance();
	const char* kind = "Mission_ParkName";
	if (missions.GetMissionIndex() != 0)
	{
		if (missions.IsMissionAction(-1))
			kind = "Mission_MissionName";
		else
			kind = missions.IsMissionSiteB(-1) ? "Mission_SiteBName" : "Mission_ExeciseName";
	}
	const TLString base = locale->Get(kind);

	Toshi::TDateTime now{};
	TSystem::GetLocalTime(now);
	const bool isAfternoon = now.m_ucHour >= 12 && now.m_ucHour < 24;
	const int hour = isAfternoon && now.m_ucHour > 12 ? now.m_ucHour - 12 : now.m_ucHour;
	const TLString month = locale->Get(TEXT_JANUARY + now.m_ucMonth);
	const TLString half = locale->Get(isAfternoon ? TEXT_PM : TEXT_AM);
	TWString name;
	name.Format(TWString("%s - %d %s %d-%02d %s"), base.GetLocalisedString().GetString(0),
	            static_cast<int>(now.m_ucDay), month.GetLocalisedString().GetString(0), hour,
	            static_cast<int>(now.m_ucMinute), half.GetLocalisedString().GetString(0));

	TWString unique(name);
	for (int number = 1; FindSaveHeader(locale->GetTemporary(unique)) != nullptr; ++number)
		unique.Format(TWString("%s %d"), name.GetString(0), number);
	return unique;
}
