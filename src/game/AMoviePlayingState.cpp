#include "game/AMoviePlayingState.h"

#include "game/AGUISystem.h"
#include "game/AGameDialog.h"
#include "game/ALostControllerState.h"
#include "game/AMoviePlayer.h"
#include "game/AParkManager.h"
#include "game/ARootStateController.h"
#include "game/AWindowsOptionsDialog.h"
#include "game/StateLink.h"
#include "pguicore/PGUIDialog.h"
#include "toshi/render/DefineClass.h"

using Toshi::TClass;
using Toshi::TObject;

JPOG_DEFINE_NO_STATICS(AMoviePlayingState)
JPOG_DEFINE_CLASS_COMMON(AMoviePlayingState, ARootState)

namespace
{

// The codes of the keys, and of the buttons of the mouse.
constexpr int FIRST_KEY = 0x20001;
constexpr int LAST_KEY = 0x2007F;
constexpr int FIRST_MOUSE_BUTTON = 0x30001;
constexpr int LAST_MOUSE_BUTTON = 0x3000C;

void SetOptionsVisible(bool isVisible)
{
	AGameDialog* options = jpog::GetCachedGameDialog(&AWindowsOptionsDialog::m_sClass);
	if (options) // the original doesn't ask
		options->GetGUIDialog()->SetState(Toshi::TGUIWidget::STATE_VISIBLE, isVisible);
}

// An empty one for null. The original doesn't look at the length.
void CopyName(char* target, const char* name, int size)
{
	int length = 0;
	if (name)
		for (; length < size - 1 && name[length] != '\0'; ++length)
			target[length] = name[length];
	for (; length < size; ++length)
		target[length] = '\0';
}

} // namespace

// It needs a movie.
TObject* TSTDCALL AMoviePlayingState::CreateObject()
{
	return nullptr;
}

TObject* TSTDCALL AMoviePlayingState::CreateObjectInPlace(void*)
{
	return nullptr;
}

AMoviePlayingState::AMoviePlayingState(AGameController::MOVIE movie, const char* name, char* sound, bool isLooping,
                                       ARootState* next, bool isLocalised)
    : m_bLooping(isLooping), m_bLocalised(isLocalised), m_pNext(next), m_eMovie(movie)
{
	CopyName(m_szName, name, MAX_NAME);
	CopyName(m_szSound, sound, MAX_NAME);
}

AMoviePlayingState::~AMoviePlayingState() = default;

void AMoviePlayingState::ProcessControllerLoss(Toshi::TInputDevice*)
{
	m_bLostController = true;
}

bool AMoviePlayingState::ProcessLostInput(const Toshi::TInputInterface::InputEvent*, AInputMap*)
{
	return true;
}

bool AMoviePlayingState::ProcessInput(const Toshi::TInputInterface::InputEvent* event, AInputMap*)
{
	const int doodad = event->GetDoodad();
	if (event->GetEventType() == Toshi::TInputInterface::EVENT_BUTTON_DOWN &&
	    ((doodad >= FIRST_KEY && doodad <= LAST_KEY) || (doodad >= FIRST_MOUSE_BUTTON && doodad <= LAST_MOUSE_BUTTON)))
		m_bSkipped = true;
	return true;
}

bool AMoviePlayingState::OnUpdate(float deltaTime)
{
	Toshi::AMoviePlayer* player = jpog::GetMoviePlayer();
	if (player && !m_bStarted)
	{
		if (player->IsMoviePlaying())
			player->StopMovie();
		player->InitializeMoviePlayer();
		player->StartMovie(m_szName, m_bLooping, m_szSound, m_bLocalised);
		m_bStarted = true;
		SetOptionsVisible(false);
		if (!m_bInGame)
			SetGamePaused(true);
	}
	m_fUnusedTime -= deltaTime;

	const bool isPlaying = player && player->IsMoviePlaying();
	if (player && !isPlaying)
		SetGamePaused(false);
	if (isPlaying && !m_bSkipped)
		return ARootState::OnUpdate(deltaTime);

	if (player)
		player->StopMovie();
	const bool hasLostController = m_bLostController; // the original asks the deleted state
	if (m_pNext)
		GetParent()->TransferControl(m_pNext);
	else
		RemoveSelf();
	if (hasLostController)
		ARootStateController::GetRootStateController()->GetCurrentGameState().TransferControlTemporary(
		    new ALostControllerState());
	return true;
}

void AMoviePlayingState::OnInsertion()
{
	ARootState::OnInsertion();
	m_bSkipped = false;
}

void AMoviePlayingState::OnRemoval()
{
	SetOptionsVisible(true);
	ARootState::OnRemoval();
}

void AMoviePlayingState::OnActivate()
{
	ARootState::OnActivate();
	m_fUnusedTime = 1.0f;
	m_bStarted = false;
	m_bSkipped = false;
	jpog::SetPointerVisible(false);
}

void AMoviePlayingState::OnDeactivate()
{
	if (Toshi::AMoviePlayer* player = jpog::GetMoviePlayer())
		player->StopMovie();
	m_bStarted = false;
	if (!m_bInGame)
		SetGamePaused(false);
	jpog::SetPointerVisible(true);
	ARootState::OnDeactivate();
}

void AMoviePlayingState::SetGamePaused(bool isPaused)
{
	AParkManager* park = AParkManager::GetParkManager();
	if (!park || isPaused == m_bPaused)
		return;
	m_bPaused = isPaused;
	park->Pause(isPaused);
}

void AMoviePlayingState::SetInGame(bool isInGame)
{
	m_bInGame = isInGame;
}
