#include "game/ACreditsState.h"

#include "game/AGUISystem.h"
#include "game/AGameDialog.h"
#include "game/AMusicManager.h"
#include "game/AWindowsOptionsDialog.h"
#include "pguicore/PGUIDialog.h"
#include "ppropertyparser/PPropertyReader.h"
#include "ppropertyparser/PPropertyValue.h"
#include "toshi/gui/TGUIScreen.h"
#include "toshi/kernel/TLocale.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TWString.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TGUIWidget;
using Toshi::TObject;
using Toshi::TPCString;
using Toshi::TSystem;

JPOG_DEFINE_CLASS(ACreditsState, ARootState)

namespace
{

constexpr auto HUD_CREDITS = static_cast<AGUIGameHUD::HUDComponents>(0x4008); // as in the rest of the front end
constexpr float MUSIC_FADE = 0.25f;

// The options, where the player opens the credits, would be visible behind them.
void SetOptionsVisible(bool isVisible)
{
	AGameDialog* options = AGUISystem::GetGUISystem()->GetCachedGameDialog(&AWindowsOptionsDialog::m_sClass);
	if (options != nullptr) // the original doesn't ask
		options->GetGUIDialog()->SetState(TGUIWidget::STATE_VISIBLE, isVisible);
}

void FindWidgets(TGUIWidget& dialog, const char* format, TGUIWidget** widgets, int count)
{
	TCString name;
	for (int i = 0; i < count; ++i)
	{
		name.Format(format, i + 1);
		TGUIWidget* widget = dialog.FindNamedChild(name.GetString(0));
		widgets[i] = widget;
		if (widget == nullptr)
			continue;
		widget->SetState(TGUIWidget::STATE_VISIBLE, false);
		widget->SetParameter(0, PPropertyValue());
		widget->SetPlaceMode(TGUIWidget::PLACE_FIXED); // takes no space
	}
}

// Without a text it is an empty line.
void ShowText(TGUIWidget* widget, const PPropertyValue* text)
{
	if (widget == nullptr)
		return;
	if (text != nullptr)
		widget->SetParameter(0, text->GetTLString());
	widget->SetState(TGUIWidget::STATE_VISIBLE, true);
	widget->SetPlaceMode(TGUIWidget::PLACE_MANAGED);
}

} // namespace

bool ACreditsState::firstUpdate = true;

ACreditsState::ACreditsState(const char* dialog) : m_pDialog(AGUISystem::GetGUISystem()->GetSkuDialog(dialog))
{
}

ACreditsState::~ACreditsState() = default;

bool ACreditsState::ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap* map)
{
	return ARootState::ProcessInput(event, map);
}

void ACreditsState::OnInsertion()
{
	ARootState::OnInsertion();
	SetDialog();
	GetHUDState().SetBackgroundMatLib("Data/Matlibs/bkg_JPLogo.tml");
	GetHUDState().SetHUD(HUD_CREDITS);
	GetHUDState().SetContextCommands(AGUICommands::COMMAND_BACK, AGUICommands::COMMAND_NONE, AGUICommands::COMMAND_NONE,
	                                 AGUICommands::COMMAND_NONE);
	SetOptionsVisible(false);
	Load("Data/Credits.ini");
}

void ACreditsState::OnRemoval()
{
	if (m_pDialog != nullptr)
		AGUISystem::GetGUISystem()->RemoveDialog(m_pDialog);
	SetOptionsVisible(true);
	ARootState::OnRemoval();
}

void ACreditsState::OnActivate()
{
	ARootState::OnActivate();
	AGUISystem::GetGUISystem()->PushDialog(AGUISystem::DIALOG_LARGE);
	m_pDialog->SetState(TGUIWidget::STATE_VISIBLE, true);
	m_pDialog->RequestFocus();
	AMusicManager* music = AMusicManager::GetInstance();
	if (music->GetCurrentTrack() != AMusic::MUSICID_WELCOME)
		music->PlayTrack(AMusic::MUSICID_WELCOME, 0, MUSIC_FADE, true);
}

void ACreditsState::OnDeactivate()
{
	m_pDialog->SetState(TGUIWidget::STATE_VISIBLE, false);
	AGUISystem::GetGUISystem()->PopDialog();
	if (AMusicManager* music = AMusicManager::GetInstance())
		music->StopAllMusic(MUSIC_FADE);
	m_iSlide = 1;
	firstUpdate = true;
	// As in the original, the base class isn't told.
}

bool ACreditsState::OnUpdate(float deltaTime)
{
	if (firstUpdate)
	{
		firstUpdate = false;
		FindSlide(m_iSlide);
		ShowSlide();
	}
	const float time = m_fTime + deltaTime;
	if (m_iSlide > m_iSlideCount)
	{
		m_fTime = time;
		m_iSlide = 1;
		firstUpdate = true;
		RemoveSelf(); // deletes this state
		return false;
	}
	if (time < m_fSlideLength)
	{
		m_fTime = time;
	}
	else
	{
		++m_iSlide;
		m_fTime = 0.0f;
		FindSlide(m_iSlide);
		ShowSlide();
	}
	return ARootState::OnUpdate(deltaTime);
}

bool ACreditsState::ShowSlide()
{
	GetHUDState().SetBackgroundMatLib(m_oBackground.GetString(0));
	m_pDialog->Layout(-1, -1);
	m_pDialog->Pack();
	m_pDialog->SetState(TGUIWidget::STATE_VISIBLE, true);
	return true;
}

bool ACreditsState::Load(const char* file)
{
	PPropertyReader reader;
	if (!reader.Load(TCString(file), m_oSlides))
		return false;
	m_iSlideCount = m_oSlides.GetPropertyCount();
	return true;
}

bool ACreditsState::FindSlide(int slide)
{
	std::fill_n(m_apTitles, MAX_TITLES, nullptr);
	std::fill_n(m_apPersons, MAX_PERSONS, nullptr);

	Toshi::TCStringPool& strings = *TSystem::GetCStringPool();
	const TPCString slideName = strings.Get("Slide");
	const TPCString title = strings.Get("Title");
	const TPCString templateName = strings.Get("Template");
	const TPCString background = strings.Get("Background");
	const TPCString person = strings.Get("Person");

	const PProperties* properties = nullptr;
	int number = 0;
	for (auto it = m_oSlides.Begin(); it != m_oSlides.End() && number < slide; ++it)
	{
		if (it->GetName().GetName() == slideName && ++number == slide)
			properties = it->GetValue()->GetProperties();
	}
	if (properties == nullptr)
		return true;

	int line = 0;
	for (auto it = properties->Begin(); it != properties->End(); ++it)
	{
		const TPCString& name = it->GetName().GetName();
		const PPropertyValue& value = *it->GetValue();
		if (name == templateName)
		{
			const TPCString dialog = value.GetTPCString();
			if (m_pDialog == nullptr || dialog != m_pDialog->GetName())
			{
				if (m_pDialog != nullptr)
					AGUISystem::GetGUISystem()->RemoveDialog(m_pDialog);
				m_pDialog = AGUISystem::GetGUISystem()->GetSkuDialog(dialog.GetCString().GetString(0));
				SetDialog();
			}
			FindWidgets(*m_pDialog, "Person%d", m_apPersons, MAX_PERSONS);
			FindWidgets(*m_pDialog, "Title%d", m_apTitles, MAX_TITLES);
		}
		else if (name == background)
		{
			m_oBackground = value.GetTPCString().GetCString();
		}
		else if (name == title)
		{
			// Its persons begin in the same line, after an empty one. The original doesn't check the number.
			if (line > 0)
			{
				ShowText(line < MAX_TITLES ? m_apTitles[line] : nullptr, nullptr);
				++line;
			}
			ShowText(line < MAX_TITLES ? m_apTitles[line] : nullptr, &value);
		}
		else if (name == person)
		{
			PPropertyValue text = value; // the original changes the slide's
			if (value.IsType(PPropertyValue::TYPE_TPCSTRING))
				text = PPropertyValue(TSystem::GetLocale()->GetTemporary(
				    Toshi::TWString(value.GetTPCString().GetCString().GetString(0))));
			ShowText(line < MAX_PERSONS ? m_apPersons[line] : nullptr, &text);
			++line;
		}
	}
	return true;
}

// In the middle, a tenth of the screen from the top, or less if the dialog is too high for that.
void ACreditsState::SetDialog()
{
	AGUISystem* system = AGUISystem::GetGUISystem();
	const TGUIWidget& screen = *system->GetScreen();
	m_pDialog->Layout(-1, -1);
	m_pDialog->Pack();
	system->AddDialog(m_pDialog);
	const int y = std::min(screen.GetHeight() / 10,
	                       screen.GetHeight() - m_pDialog->GetHeight() - AGUISystem::SCREEN_MARGIN_BOTTOM);
	m_pDialog->SetPosition((screen.GetWidth() - m_pDialog->GetWidth()) / 2, y);
}
