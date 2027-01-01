#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/AMoviePlayer.h"
#include "game/CriLibrary.h"
#include "toshi/kernel/strings/TCString.h"

namespace Toshi
{

class TSpriteMaterial;
class TTextureResource;

// The movie player on the library of CRI (SimJP.exe), for `.sfd` files. Nothing creates it, and the game has no such
// files.
class ACRIMoviePlayer : public AMoviePlayer
{
public:
	ACRIMoviePlayer();
	~ACRIMoviePlayer() override;

	bool InitializeMoviePlayer() override;
	bool ShutdownMoviePlayer() override;
	bool Update(float deltaTime) override; // whether a movie is playing
	bool StartMovie(char* name, bool isLooping, char* sound, bool isLocalised) override;
	bool StopMovie() override;
	bool IsMoviePlaying() override;
	bool RenderToFrameBuffer() override; // the next frame, into the texture
	void SetLocaleInfoA(char* path) override;
	bool Render() override;
	bool GetTextureUVs(TVector2& topLeft, TVector2& bottomRight) override;
	bool RenderToTexture(TTextureResource* texture) override;
	TTextureResource* GetTexture() override;
	virtual void SetLocaleInfoAIX(char* path); // of the sound

	// Almost all of them always return false.
	bool InitializeVideoResource();
	bool InitializeAudioResource();
	bool FreeVideoResource();
	bool FreeAudioResource();
	bool InitializeDolby(); // does nothing
	bool FreeDolby();       // does nothing
	bool LoadMovie(char* name);
	unsigned char* GetFrameBufferBits(); // null
	int GetFrameBufferWidth();
	int GetFrameBufferHeight();

private:
	static void CRI_err_func(void* player, char* message); // does nothing
	void ConvertARGBToRGBA(unsigned char* pixels, int width, int height);

	static constexpr int PATH_SIZE = 0x100;

	// Our names.
	void* m_pSoundDevice; // undefined until InitializeMoviePlayer, as the other fields without a value
	int m_iDirectory;
	int m_aiUnused18[2];
	jpog::CriLibrary::Settings m_oSettings;
	jpog::CriLibrary::MovieSettings m_oMovieSettings;
	void* m_pMovie = nullptr;
	jpog::CriLibrary::Frame m_oFrame;
	int m_iTextureWidth = 0x400;
	int m_iTextureHeight = 0x200;
	int m_iMovieWidth;
	int m_iMovieHeight;
	TTextureResource* m_pTexture = nullptr;
	TCString m_oUnusedC8;
	char m_szMovie[PATH_SIZE];
	char m_szSound[PATH_SIZE];
	int m_iUnused2D0;
	TSpriteMaterial* m_pMaterial;
};

JPOG_ASSERT_SIZE(ACRIMoviePlayer, 0x2D8);

} // namespace Toshi
