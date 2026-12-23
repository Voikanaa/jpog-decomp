#pragma once

#include "game/AMoviePlayer.h"

struct BINK;
struct IDirectSound;

namespace Toshi
{

class TSpriteMaterial;
class TTextureResource;

// The movie player on the original Bink library (SimJP.exe). A frame is copied into six 256x256
// textures. The layout is not the original's.
class ABINKMoviePlayer : public AMoviePlayer
{
public:
	~ABINKMoviePlayer() override;

	void InitializeMoviePlayer() override;
	void ShutdownMoviePlayer() override;
	void Update(float deltaTime) override;
	bool StartMovie(const char* name, bool loop) override;
	void StopMovie() override;
	bool IsMoviePlaying() const override;
	void Render() override;

private:
	void InitializeVideoResource();
	void InitializeAudioResource();
	void FreeVideoResource();
	void FreeAudioResource();
	void RenderToTiles();

	static constexpr int TILE_COUNT = 6;

	BINK* m_pMovie = nullptr;
	IDirectSound* m_pDirectSound = nullptr;
	TTextureResource* m_apTextures[TILE_COUNT] = {};
	TSpriteMaterial* m_apMaterials[TILE_COUNT] = {};
	unsigned int m_uiFrame = 0;
	bool m_bInitialized = false;
	bool m_bLoop = false;
	bool m_bFrameReady = false;
};

} // namespace Toshi
