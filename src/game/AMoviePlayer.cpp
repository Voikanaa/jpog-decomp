#include "game/AMoviePlayer.h"

namespace Toshi
{

AMoviePlayer::AMoviePlayer() = default;
AMoviePlayer::~AMoviePlayer() = default;

bool AMoviePlayer::InitializeMoviePlayer()
{
	m_bInitialized = true;
	return false;
}

bool AMoviePlayer::ShutdownMoviePlayer()
{
	m_bInitialized = false;
	return false;
}

bool AMoviePlayer::Update(float)
{
	return false;
}

bool AMoviePlayer::StartMovie(char*, bool, char*, bool)
{
	return false;
}

bool AMoviePlayer::CloseMovie()
{
	return false;
}

bool AMoviePlayer::StopMovie()
{
	m_bStopped = true;
	return false;
}

bool AMoviePlayer::PauseMovie(bool isPaused)
{
	m_bPaused = isPaused;
	return false;
}

bool AMoviePlayer::IsMoviePlaying()
{
	return !m_bStopped;
}

bool AMoviePlayer::IsPaused()
{
	return m_bPaused;
}

bool AMoviePlayer::RenderToFrameBuffer()
{
	return false;
}

bool AMoviePlayer::IsInitialized()
{
	return m_bInitialized;
}

void AMoviePlayer::SetLocaleInfoA(char*)
{
}

bool AMoviePlayer::FrameReady()
{
	return m_bFrameReady;
}

void AMoviePlayer::RenderMovie(bool isRendered)
{
	m_bRender = isRendered;
}

bool AMoviePlayer::Render()
{
	return false;
}

bool AMoviePlayer::Render_BackBufferBlit()
{
	return false;
}

void AMoviePlayer::SetDoAudio(bool isPlayed)
{
	m_bDoAudio = isPlayed;
}

void AMoviePlayer::SetDoVideo(bool isPlayed)
{
	m_bDoVideo = isPlayed;
}

void AMoviePlayer::SetFullScreen(bool isFullScreen)
{
	m_bFullScreen = isFullScreen;
}

void AMoviePlayer::SetFrameReady(bool isReady)
{
	m_bFrameReady = isReady;
}

bool AMoviePlayer::GetTextureUVs(TVector2&, TVector2&)
{
	return false;
}

bool AMoviePlayer::IsFullScreen()
{
	return m_bFullScreen;
}

bool AMoviePlayer::RenderToTexture(TTextureResource*)
{
	return false;
}

TTextureResource* AMoviePlayer::GetTexture()
{
	return nullptr;
}

} // namespace Toshi
