#include "game/AFrontEndSplashState.h"

#include "game/AFrontEndMainMenuState.h"
#include "game/AGUISystem.h"
#include "game/AMoviePlayer.h"
#include "game/ASoundManager.h"
#include "game/StateLink.h"
#include "toshi/input/TInputDevice.h"
#include "toshi/kernel/TSystem.h"
#include "toshi/kernel/strings/TCString.h"
#include "toshi/kernel/strings/TCStringPool.h"
#include "toshi/render/DefineClass.h"

#include <algorithm>
#include <array>

using Toshi::TClass;
using Toshi::TCString;
using Toshi::TGUIWidget;
using Toshi::TInputDeviceKeyboard;
using Toshi::TInputInterface;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AFrontEndSplashState, AFrontEndState)

namespace
{

constexpr int LOGO_COUNT = 1;
constexpr float LICENCE_TIME = 5.0f;
constexpr const char* LICENCE_PICTURE = "Data/Matlibs/bkg_Lic_pc.tml";
constexpr const char* TITLE_PICTURE = "Data/Matlibs/bkg_JPLogo.tml";

// The buttons of a gamepad, the left button of the mouse, Space and Enter.
constexpr std::array SKIP_DOODADS = {0x10006,
                                     0x10005,
                                     0x10009,
                                     0x1000A,
                                     0x1000B,
                                     0x1000C,
                                     0x30001,
                                     static_cast<int>(TInputDeviceKeyboard::KEY_SPACE),
                                     static_cast<int>(TInputDeviceKeyboard::KEY_RETURN)};

// Shared by all splash states, and never set back.
bool s_bPlaysIntro = true;
float s_fLicenceTime = LICENCE_TIME; // what is left
float s_fTitleTime = 3.0f;

void StopMovie()
{
	if (Toshi::AMoviePlayer* player = jpog::GetMoviePlayer())
		player->StopMovie();
}

} // namespace

bool AFrontEndSplashState::firstCmdPress = true;
float AFrontEndSplashState::sm_fLogoDisplayTime = 2.5f;
bool AFrontEndSplashState::s_bLoadedSound = false;
TCString AFrontEndSplashState::sm_asLogoScreens[LOGO_COUNT] = {"Data/Matlibs/bkg_bink.tml"};

AFrontEndSplashState::AFrontEndSplashState(bool showsLogos, float time) : m_fTime(time), m_bShowsLogos(showsLogos)
{
	SetAllowExit(false);
}

AFrontEndSplashState::~AFrontEndSplashState() = default;

void AFrontEndSplashState::OpenMainMenu()
{
	if (Toshi::AMoviePlayer* player = jpog::GetMoviePlayer())
	{
		player->StopMovie();
		player->ShutdownMoviePlayer();
	}
	TransferControl(jpog::CreateMainMenuState());
}

bool AFrontEndSplashState::ProcessLostInput(const TInputInterface::InputEvent*, AInputMap*)
{
	return true;
}

bool AFrontEndSplashState::ProcessInput(const TInputInterface::InputEvent* event, AInputMap* map)
{
	if (m_bHasStarted && event->GetEventType() == TInputInterface::EVENT_BUTTON_DOWN &&
	    std::find(SKIP_DOODADS.begin(), SKIP_DOODADS.end(), event->GetDoodad()) != SKIP_DOODADS.end())
	{
		OpenMainMenu();
		return true;
	}
	return ARootState::ProcessInput(event, map);
}

bool AFrontEndSplashState::ProcessCommand(AGUICommands::eSimJPCommandEnum command, TGUIWidget* widget)
{
	constexpr auto FIRST = AGUICommands::COMMAND_OK; // up to Start they close or confirm something
	constexpr auto LAST = AGUICommands::COMMAND_START;
	if (m_bHasStarted && command >= FIRST && command <= LAST)
	{
		OpenMainMenu();
		jpog::SetPointerVisible(true);
		return true;
	}
	return ARootState::ProcessCommand(command, widget);
}

bool AFrontEndSplashState::OnUpdate(float deltaTime)
{
	if (m_bShowsLogos)
	{
		if (s_fLicenceTime > 0.0f)
		{
			// The second update loads the sounds, so that the licences are already on the screen.
			if (s_fLicenceTime < LICENCE_TIME && !s_bLoadedSound)
			{
				ASoundManager::GetInstance()->SetLocale();
				ASoundManager::GetInstance()->LoadInitialSections();
				s_bLoadedSound = true;
			}
			s_fLicenceTime -= deltaTime;
			return ARootState::OnUpdate(deltaTime);
		}
		if (!m_bIsLogoShown)
		{
			GetHUDState().ClearBackgroundPicture();
			GetHUDState().SetBackgroundMatLib(sm_asLogoScreens[m_iLogo].GetString(0));
			m_bIsLogoShown = true;
		}
		if (RunLogoState(deltaTime))
			return ARootState::OnUpdate(deltaTime);
	}

	m_bHasStarted = true;
	Toshi::AMoviePlayer* player = jpog::GetMoviePlayer();
	if (s_bPlaysIntro)
	{
		s_bPlaysIntro = false;
		if (player != nullptr && !player->IsMoviePlaying())
		{
			char movie[] = "Intro";
			char sound[] = "Intro";
			player->StartMovie(movie, false, sound, true);
			GetHUDState().ClearBackgroundPicture();
		}
		return ARootState::OnUpdate(deltaTime);
	}
	if (player == nullptr)
	{
		SetStartScreen(deltaTime);
		m_fTime += deltaTime;
		return ARootState::OnUpdate(deltaTime);
	}
	if (player->IsMoviePlaying())
		player->RenderMovie(true);
	else
	{
		player->RenderMovie(false);
		SetStartScreen(deltaTime);
		m_fTime += deltaTime;
	}
	if (m_fTime > m_fTimeLimit)
	{
		s_bPlaysIntro = true;
		m_fTime = 0.0f;
	}
	return ARootState::OnUpdate(deltaTime);
}

void AFrontEndSplashState::SetStartScreen(float deltaTime)
{
	s_fTitleTime -= deltaTime;
	if (s_fTitleTime < 0.0f)
		TransferControl(jpog::CreateMainMenuState());
	else
		GetHUDState().SetBackgroundMatLib(TITLE_PICTURE);
}

bool AFrontEndSplashState::RunLogoState(float deltaTime)
{
	if (m_iLogo >= LOGO_COUNT)
		return false;
	const float time = m_fLogoTime + deltaTime;
	if (time < sm_fLogoDisplayTime)
	{
		m_fLogoTime = time;
		return true;
	}
	++m_iLogo;
	m_fLogoTime = 0.0f;
	if (m_iLogo >= LOGO_COUNT)
		return false;
	GetHUDState().ClearBackgroundPicture();
	GetHUDState().SetBackgroundMatLib(sm_asLogoScreens[m_iLogo].GetString(0));
	return true;
}

void AFrontEndSplashState::OnInsertion()
{
	AFrontEndState::OnInsertion();
	if (m_bShowsLogos)
		GetHUDState().SetBackgroundMatLib(LICENCE_PICTURE);
}

void AFrontEndSplashState::OnRemoval()
{
	AFrontEndState::OnRemoval();
	StopMovie();
}

void AFrontEndSplashState::OnActivate()
{
	ARootState::OnActivate();
	jpog::SetPointerVisible(false);
	TGUIWidget* dialog =
	    jpog::GetGUIInterface()->FindTopLevelInstance(Toshi::TSystem::GetCStringPool()->Get("LoadStatusDialog"), 0);
	const auto height = static_cast<float>(dialog->GetScreen()->GetHeight());
	int x = 0;
	int y = 0;
	dialog->GetPosition(x, y);
	dialog->SetPosition(x, static_cast<int>(height - height / 480.0f * 70.0f));
	if (Toshi::AMoviePlayer* player = jpog::GetMoviePlayer())
	{
		player->SetDoAudio(true);
		player->InitializeMoviePlayer();
	}
}

void AFrontEndSplashState::OnDeactivate()
{
	StopMovie();
	ARootState::OnDeactivate();
}
