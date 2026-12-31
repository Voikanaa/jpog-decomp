#include "game/AFrontEndMovieState.h"

#include "game/AMusicManager.h"
#include "game/ASoundManager.h"
#include "pguicore/PGUIDialog.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_CLASS(AFrontEndMovieState, AFrontEndDialogState)

namespace
{

constexpr float SECONDS = 10.0f;
constexpr float MUSIC_FADE = 0.25f;

} // namespace

AFrontEndMovieState::AFrontEndMovieState() : AFrontEndDialogState("FrontEndMovie")
{
}

AFrontEndMovieState::~AFrontEndMovieState() = default;

bool AFrontEndMovieState::OnUpdate(float deltaTime)
{
	m_fTimeLeft -= deltaTime;
	AFrontEndDialogState::OnUpdate(deltaTime);
	if (m_fTimeLeft <= 0.0f)
		RemoveSelf();
	return true;
}

void AFrontEndMovieState::OnInsertion()
{
	AFrontEndDialogState::OnInsertion();
	m_pDialog->SetPosition(0, 0);
	GetHUDState().ClearBackgroundPicture();
}

void AFrontEndMovieState::OnRemoval()
{
	AFrontEndDialogState::OnRemoval();
}

void AFrontEndMovieState::OnActivate()
{
	m_fTimeLeft = SECONDS;
	AFrontEndDialogState::OnActivate();
}

void AFrontEndMovieState::OnDeactivate()
{
	ASoundManager::GetInstance()->StopAllSounds();
	AMusicManager::GetInstance()->StopAllMusic(MUSIC_FADE);
	AFrontEndDialogState::OnDeactivate();
}

void AFrontEndMovieState::Render()
{
}
