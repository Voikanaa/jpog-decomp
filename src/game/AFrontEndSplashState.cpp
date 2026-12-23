#include "game/AFrontEndSplashState.h"

#include "game/AApplication.h"
#include "game/AFrontEndMainMenuState.h"
#include "game/AGUISystem.h"
#include "game/AMoviePlayer.h"
#include "game/ARootTask.h"
#include "game/ASoundManager.h"

using namespace Toshi;

namespace
{

constexpr float kLicencesTime = 5.0f;
constexpr float kLogoTime = 2.5f;
constexpr float kTitleTime = 3.0f;

} // namespace

TClass AFrontEndSplashState::m_sClass("AFrontEndSplashState", &AFrontEndState::m_sClass, nullptr, nullptr, nullptr,
                                      nullptr, 0x10000);

TClass& AFrontEndSplashState::GetClass() const
{
	return m_sClass;
}

void AFrontEndSplashState::OnInsertion()
{
	AFrontEndState::OnInsertion();
	SetStep(Step::Licences);
}

void AFrontEndSplashState::OnActivate()
{
	AFrontEndState::OnActivate();
	AGUISystem::GetGUISystem()->GetScreen()->SetPointerVisible(false);
}

void AFrontEndSplashState::OnDeactivate()
{
	g_oTheApp.GetRootTask()->GetMoviePlayer()->StopMovie();
	AFrontEndState::OnDeactivate();
}

void AFrontEndSplashState::SetStep(Step step)
{
	m_eStep = step;
	m_fTime = 0.0f;
	switch (step)
	{
	case Step::Licences:
		GetHUDState().SetBackgroundMatLib("Data/Matlibs/bkg_Lic_pc.tml");
		break;
	case Step::Logo:
		GetHUDState().SetBackgroundMatLib("Data/Matlibs/bkg_bink.tml");
		break;
	case Step::Intro:
	{
		AMoviePlayer* player = g_oTheApp.GetRootTask()->GetMoviePlayer();
		player->SetDoAudio(true);
		player->StartMovie("Intro", false);
		GetHUDState().ClearBackgroundPicture();
		break;
	}
	case Step::Title:
		GetHUDState().SetBackgroundMatLib("Data/Matlibs/bkg_JPLogo.tml");
		break;
	}
}

bool AFrontEndSplashState::OnUpdate(float deltaTime)
{
	// The first update has a long time, as it includes loading; the sounds then load while the
	// licences show.
	const bool firstUpdate = m_eStep == Step::Licences && m_fTime == 0.0f;
	if (!firstUpdate && !m_bLoadedSound)
	{
		ASoundManager::GetInstance()->LoadInitialSections();
		m_bLoadedSound = true;
	}
	m_fTime += firstUpdate ? 0.001f : deltaTime;
	switch (m_eStep)
	{
	case Step::Licences:
		if (m_fTime > kLicencesTime)
			SetStep(Step::Logo);
		break;
	case Step::Logo:
		if (m_fTime >= kLogoTime)
			SetStep(Step::Intro);
		break;
	case Step::Intro:
		if (!g_oTheApp.GetRootTask()->GetMoviePlayer()->IsMoviePlaying())
			SetStep(Step::Title);
		break;
	case Step::Title:
		if (m_fTime > kTitleTime)
			TransferControl(new AFrontEndMainMenuState());
		break;
	}
	return true;
}
