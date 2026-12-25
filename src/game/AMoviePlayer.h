#pragma once

#include "common/layout.h"

namespace Toshi
{

class TTextureResource;
class TVector2;

// Plays the game's movies (SimJP.exe): one at a time, drawn over the whole screen behind the GUI. This one plays
// nothing. The meaning of most results is unknown, as nothing uses them.
class AMoviePlayer
{
public:
	AMoviePlayer();
	AMoviePlayer(const AMoviePlayer&) = delete;
	AMoviePlayer& operator=(const AMoviePlayer&) = delete;
	virtual ~AMoviePlayer();

	virtual bool InitializeMoviePlayer();
	// Frees the textures; StartMovie creates them again.
	virtual bool ShutdownMoviePlayer();
	// Decodes the next frame when it is time for it.
	virtual bool Update(float deltaTime);
	// Plays `Data/Movies/<name>.bik`, or one in the player's language. False if that isn't possible.
	virtual bool StartMovie(char* name, bool isLooping, char* sound, bool isLocalised);
	virtual bool CloseMovie();
	virtual bool StopMovie();
	virtual bool PauseMovie(bool isPaused);
	virtual bool IsMoviePlaying();
	virtual bool IsPaused();
	virtual bool RenderToFrameBuffer();
	virtual bool IsInitialized();
	// Finds the file of a movie in the player's language. The "A" is from a macro of Windows.
	virtual void SetLocaleInfoA(char* path);
	virtual bool FrameReady();
	virtual void RenderMovie(bool isRendered); // whether Render draws anything
	virtual bool Render();
	virtual bool Render_BackBufferBlit();
	// For the next StartMovie.
	virtual void SetDoAudio(bool isPlayed);
	virtual void SetDoVideo(bool isPlayed);
	virtual void SetFullScreen(bool isFullScreen);
	virtual void SetFrameReady(bool isReady);

private:
	virtual bool GetTextureUVs(TVector2& topLeft, TVector2& bottomRight);
	virtual bool IsFullScreen();
	virtual bool RenderToTexture(TTextureResource* texture);
	virtual TTextureResource* GetTexture();

protected:
	bool m_bStopped = true;
	bool m_bInitialized = false;
	bool m_bLoop = false; // the original leaves this one, sound and video undefined
	bool m_bFrameReady = false;
	bool m_bFullScreen = true;
	bool m_bDoAudio = true;
	bool m_bDoVideo = true;
	bool m_bPaused = false;
	bool m_bRender = true;
};

JPOG_ASSERT_SIZE(AMoviePlayer, 0x10);

} // namespace Toshi
