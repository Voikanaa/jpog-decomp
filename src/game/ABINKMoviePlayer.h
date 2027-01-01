#pragma once

#include "common/abi.h"
#include "common/layout.h"
#include "game/AMoviePlayer.h"

struct BINK;

namespace Toshi
{

class TSpriteMaterial;
class TTextureResource;

// The movie player on the Bink library (SimJP.exe). A frame of 640x448 is copied into six 256x256 textures.
// Quirk `bink-flags`: it has its own copies of most flags of the base class, so that IsInitialized, for example, is
// always false. Shutting it down or deleting it doesn't stop a movie, and a movie only has sound if the player is
// initialised first.
class ABINKMoviePlayer : public AMoviePlayer
{
public:
	ABINKMoviePlayer();
	~ABINKMoviePlayer() override;

	bool InitializeMoviePlayer() override;
	bool ShutdownMoviePlayer() override;
	bool Update(float deltaTime) override;
	bool StartMovie(char* name, bool isLooping, char* sound, bool isLocalised) override;
	bool CloseMovie() override; // does nothing
	bool StopMovie() override;
	bool IsMoviePlaying() override;
	bool RenderToFrameBuffer() override; // the next frame, into the six textures
	void SetLocaleInfoA(char* path) override;
	bool Render() override;
	bool GetTextureUVs(TVector2& topLeft, TVector2& bottomRight) override;
	bool RenderToTexture(TTextureResource* texture) override; // the next frame, into one texture
	TTextureResource* GetTexture() override;
	virtual bool InitializeVideoResource();
	virtual bool InitializeAudioResource();
	virtual bool FreeVideoResource();
	virtual bool FreeAudioResource();
	virtual bool LoadMovie(char* name); // does nothing
	// Copies the frame and makes a square of `width` pixels opaque. Only for a square buffer, or a higher one.
	virtual bool RenderToFrameBuffer(unsigned char* buffer, int width, int height, int pitch, int x, int y, int sourceX,
	                                 int sourceY);
	virtual unsigned char* GetFrameBufferBits(); // null
	virtual int GetFrameBufferWidth();
	virtual int GetFrameBufferHeight();
	virtual bool CanRenderTiles(); // false, although it does
	virtual bool GetBuffer();      // decodes a frame
	virtual bool ReleaseBuffer();  // goes on to the next frame

	bool RenderToTiles();
	void BinkSleep(int microseconds);                  // collects short times until they are more than a millisecond
	void SetCurrentTexture(TTextureResource* texture); // only if there is none
	TTextureResource* GetCurrentTexture();

private:
	static void* TSTDCALL RADMEMALLOC(unsigned long size);
	static void TSTDCALL RADMEMFREE(void* memory);

	static constexpr int TILE_COUNT = 6;
	static constexpr int PATH_SIZE = 0x100;

	// A part of the frame in one of the textures.
	struct Tile
	{
		TTextureResource* pTexture;
		TSpriteMaterial* pMaterial;
		float fLeft; // in the frame
		float fTop;
		float fRight;
		float fBottom;
		float fU0;
		float fV0;
		float fU1;
		float fV1;
	};

	// Our names.
	char m_szMovie[PATH_SIZE]; // undefined until StartMovie, as the other fields without a value
	char m_szSound[PATH_SIZE]; // unused
	bool m_bIsStopped = true;
	bool m_bIsInitialized = false;
	bool m_bHasFrame;
	bool m_bIsFrameDue;
	bool m_bIsFrameDone; // since the last Update
	BINK* m_pMovie = nullptr;
	int m_iUnused21C = 0;
	unsigned int m_uiFrame;
	int m_iTextureWidth = 0;
	int m_iTextureHeight = 0;
	int m_iMovieWidth;
	int m_iMovieHeight;
	unsigned char* m_pFrameBuffer = nullptr;
	int m_aiUnused238[2];
	TTextureResource* m_apTextures[2] = {}; // for the whole frame; only the first is used, and only by GetTexture
	TTextureResource* m_apTileTextures[TILE_COUNT] = {};
	TSpriteMaterial* m_apTileMaterials[TILE_COUNT];
	void* m_pSoundDevice;
	int m_iTexture = 0;
	Tile m_aTiles[TILE_COUNT];
};

JPOG_ASSERT_SIZE(ABINKMoviePlayer, 0x370);

} // namespace Toshi
